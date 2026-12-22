/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
DiyPower.ino  (DIY builder fork)

  Board power rails, PMICs and the second I2C bus, run first in diyApplySettings() so the display,
  LoRa radio, GNSS and microSD have power before anything talks to them.

  diyPowerType (DIY_POWER_TYPE_e):
    HELTEC_VEXT      diyPinPowerEnable (Vext_Ctrl) driven LOW (P-FET), Heltec V3 / Wireless Paper
    ENABLE_PIN_HIGH  diyPinPowerEnable (and diyPinPowerEnable2) driven HIGH: LilyGO PIN_POWER_ON,
                     Feather S3 I2C_POWER / NeoPixel power
    M5_CORES3        AXP2101 (0x34) + AW9523B (0x58) on the second I2C bus (12/11)
    M5_CORE2         AXP192 (v1.0) or AXP2101 (v1.1) at 0x34 on the second I2C bus (21/22), told apart by
                     register 0x03 (0x03 = AXP192, 0x4A = AXP2101)
    TBEAM_SUPREME    AXP2101 on the second I2C bus (42/41): ALDO1-4, BLDO1-2 at 3.3 V
  Register values: research boards2/DISPLAY_BOARDS.md (M5Unified / M5GFX / LilyGO sources), summarised
  in docs/hardware/DISPLAY_BOARDS.md. Battery state on the AXP boards comes from the PMIC (fuel gauge
  register 0xA4 on the AXP2101, battery voltage 0x78/0x79 on the AXP192).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

static TwoWire *diyWire2 = nullptr; // Second I2C bus (internal: PMIC, touch, onboard OLED)
static uint8_t diyPmicChip = 0;     // 0 none, 1 AXP2101, 2 AXP192

//----------------------------------------
// The second I2C bus, started on first use. It is the upstream i2c_1 when the display sits on it.
//----------------------------------------
TwoWire *diyI2c2()
{
    if (diyWire2)
        return diyWire2;
    if (settings.diyPinI2c2Sda < 0 || settings.diyPinI2c2Scl < 0)
        return nullptr;
    if (i2c_1 == nullptr)
        i2c_1 = new TwoWire(1);
    if (i2c_1 == nullptr)
        return nullptr;
    if (!i2c_1->begin(settings.diyPinI2c2Sda, settings.diyPinI2c2Scl, 400000))
        return nullptr;
    diyWire2 = i2c_1;
    return diyWire2;
}

// Bus for a device: second bus if selected and wired, else the main bus (i2c_0)
TwoWire *diyI2cFor(uint8_t busSetting)
{
    if (busSetting == 1)
        return diyI2c2();
    return online.i2c ? i2c_0 : nullptr;
}

//----------------------------------------
// Register helpers
//----------------------------------------
static bool diyRegWrite(TwoWire *w, uint8_t addr, uint8_t reg, uint8_t value)
{
    if (!w)
        return false;
    w->beginTransmission(addr);
    w->write(reg);
    w->write(value);
    return w->endTransmission() == 0;
}

static int diyRegRead(TwoWire *w, uint8_t addr, uint8_t reg)
{
    if (!w)
        return -1;
    w->beginTransmission(addr);
    w->write(reg);
    if (w->endTransmission(false) != 0)
        return -1;
    if (w->requestFrom(addr, (uint8_t)1) != 1)
        return -1;
    return w->read();
}

static void diyRegBits(TwoWire *w, uint8_t addr, uint8_t reg, uint8_t setBits, uint8_t clearBits)
{
    int v = diyRegRead(w, addr, reg);
    if (v < 0)
        return;
    diyRegWrite(w, addr, reg, (uint8_t)((v & ~clearBits) | setBits));
}

static void diyPowerPin(int8_t pin, bool level)
{
    if (pin < 0)
        return;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, level);
}

//----------------------------------------
// Called first by diyApplySettings()
//----------------------------------------
void diyPowerBegin()
{
    const uint8_t AXP = 0x34;
    const uint8_t AW = 0x58;
    TwoWire *w = nullptr;

    switch (settings.diyPowerType)
    {
    case DIY_POWER_HELTEC_VEXT:
        diyPowerPin(settings.diyPinPowerEnable, LOW);
        diyPowerPin(settings.diyPinPowerEnable2, LOW);
        delay(50); // Vext rail settles before the OLED / e-paper / LoRa PA is touched
        break;

    case DIY_POWER_ENABLE_PIN_HIGH:
        diyPowerPin(settings.diyPinPowerEnable, HIGH);
        diyPowerPin(settings.diyPinPowerEnable2, HIGH);
        delay(20);
        break;

    case DIY_POWER_M5_CORES3:
        w = diyI2c2();
        if (diyRegRead(w, AXP, 0x03) < 0)
        {
            systemPrintln("DIY power: AXP2101 not found on the second I2C bus");
            break;
        }
        diyPmicChip = 1;
        diyRegBits(w, AXP, 0x23, 0, 0x1F);   // DCDC1-5 UVP power-off disabled
        diyRegWrite(w, AXP, 0x94, 28);       // ALDO3 3.3 V (camera)
        diyRegWrite(w, AXP, 0x95, 28);       // ALDO4 3.3 V (microSD)
        diyRegWrite(w, AXP, 0x99, 26);       // DLDO1 backlight level
        diyRegWrite(w, AXP, 0x90, 0xBF);     // ALDO1-4, BLDO1-2, DLDO1 (backlight) on
        diyRegWrite(w, AXP, 0x30, 0x0F);     // ADCs on (battery / VBUS voltage)
        diyRegBits(w, AW, 0x02, 0x05, 0);    // P0_0 TOUCH_RST, P0_2 speaker amp reset high
        diyRegBits(w, AW, 0x03, 0x83, 0);    // P1_0 CAM_RST, P1_1 LCD_RST released, P1_7 BOOST_EN (5 V out)
        diyRegWrite(w, AW, 0x04, 0x18);      // P0 direction: P0_3 / P0_4 inputs
        diyRegWrite(w, AW, 0x05, 0x0C);      // P1 direction: P1_2 TOUCH_INT, P1_3 AW_INT inputs
        diyRegWrite(w, AW, 0x11, 0x10);      // GCR: port 0 push-pull
        diyRegWrite(w, AW, 0x12, 0xFF);      // P0 GPIO mode
        diyRegWrite(w, AW, 0x13, 0xFF);      // P1 GPIO mode
        diyRegBits(w, AW, 0x02, 0x02, 0);    // P0_1 BUS_OUT_EN: 5 V to Port A/B/C on battery
        delay(50);
        break;

    case DIY_POWER_M5_CORE2: {
        w = diyI2c2();
        int id = diyRegRead(w, AXP, 0x03);
        if (id == 0x4A) // AXP2101 (Core2 v1.1)
        {
            diyPmicChip = 1;
            diyRegBits(w, AXP, 0x23, 0, 0x1F); // UVP power-off disabled
            diyRegWrite(w, AXP, 0x82, 0x12);   // DCDC1 3.3 V
            diyRegWrite(w, AXP, 0x84, 0x6A);   // DCDC3 3.3 V
            diyRegBits(w, AXP, 0x80, 0x05, 0); // DCDC1 + DCDC3 on
            diyRegWrite(w, AXP, 0x95, 28);     // ALDO4 3.3 V
            diyRegBits(w, AXP, 0x90, 0x08, 0); // ALDO4 on (LCD, microSD, touch)
            diyRegBits(w, AXP, 0x90, 0, 0x02); // ALDO2 low: LCD + touch reset
            delay(20);
            diyRegBits(w, AXP, 0x90, 0x02, 0); // ALDO2 high: release reset
            diyRegWrite(w, AXP, 0x96, 26);     // BLDO1 backlight level
            diyRegWrite(w, AXP, 0x97, 28);     // BLDO2 3.3 V (boost enable)
            diyRegBits(w, AXP, 0x90, 0x30, 0); // BLDO1 backlight + BLDO2 (5 V bus out) on
            diyRegWrite(w, AXP, 0x30, 0x0F);   // ADCs on
        }
        else if (id >= 0) // AXP192 (Core2 v1.0)
        {
            diyPmicChip = 2;
            int r95 = diyRegRead(w, AXP, 0x95);
            if (r95 >= 0)
                diyRegWrite(w, AXP, 0x95, (uint8_t)((r95 & 0x72) | 0x84)); // GPIO4 as output
            diyRegBits(w, AXP, 0x28, 0xF0, 0);                             // LDO2 3.3 V (LCD)
            diyRegBits(w, AXP, 0x12, 0x04, 0);                             // LDO2 on
            diyRegBits(w, AXP, 0x92, 0, 0x07);                             // GPIO1 open drain (green LED)
            diyRegBits(w, AXP, 0x96, 0, 0x02);                             // GPIO4 low: LCD + touch reset
            delay(20);
            diyRegBits(w, AXP, 0x96, 0x02, 0);                             // release reset
            diyRegWrite(w, AXP, 0x27, (uint8_t)((200 >> 3) + 72));         // DC3 backlight level
            diyRegBits(w, AXP, 0x12, 0x02, 0);                             // DC3 (backlight) on
            diyRegWrite(w, AXP, 0x90, 0x02);                               // GPIO0 LDO for the 5 V boost
            diyRegBits(w, AXP, 0x12, 0x40, 0);                             // EXTEN: 5 V bus out
            diyRegWrite(w, AXP, 0x82, 0xFF);                               // ADCs on (battery voltage)
        }
        else
            systemPrintln("DIY power: no AXP192 / AXP2101 on the second I2C bus");
        delay(50);
        break;
    }

    case DIY_POWER_TBEAM_SUPREME:
        w = diyI2c2();
        if (diyRegRead(w, AXP, 0x03) < 0)
        {
            systemPrintln("DIY power: AXP2101 not found on the second I2C bus");
            break;
        }
        diyPmicChip = 1;
        for (uint8_t reg = 0x92; reg <= 0x97; reg++)
            diyRegWrite(w, AXP, reg, 0x1C); // ALDO1-4, BLDO1-2 at 3.3 V
        if (esp_reset_reason() == ESP_RST_POWERON)
        {
            // Cold boot: power-cycle the sensor and SD rails to free a stuck bus (LilyGO does the same)
            diyRegBits(w, AXP, 0x90, 0, 0x13);
            delay(250);
        }
        diyRegBits(w, AXP, 0x90, 0x3F, 0); // ALDO1 OLED, ALDO2 sensors, ALDO3 LoRa, ALDO4 GNSS, BLDO1 SD, BLDO2 header
        diyRegWrite(w, AXP, 0x30, 0x0F);   // ADCs on
        delay(50);
        break;

    default:
        break;
    }

    // Battery divider enable (Heltec ADC_Ctrl, T-Display ADC_EN): on only while reading, see diyBatteryUpdate()
    if (settings.diyPinBatteryEnable >= 0)
        diyPowerPin(settings.diyPinBatteryEnable, !settings.diyBatteryEnableActiveHigh);
}

//----------------------------------------
// Backlight through the PMIC (M5Stack), used by the display code
//----------------------------------------
bool diyPowerBacklight(bool on)
{
    TwoWire *w = diyWire2;
    if (!w || !diyPmicChip)
        return false;
    const uint8_t AXP = 0x34;
    if (settings.diyPowerType == DIY_POWER_M5_CORES3)
        diyRegBits(w, AXP, 0x90, on ? 0x80 : 0, on ? 0 : 0x80); // DLDO1
    else if (settings.diyPowerType == DIY_POWER_M5_CORE2 && diyPmicChip == 1)
        diyRegBits(w, AXP, 0x90, on ? 0x10 : 0, on ? 0 : 0x10); // BLDO1
    else if (settings.diyPowerType == DIY_POWER_M5_CORE2 && diyPmicChip == 2)
        diyRegBits(w, AXP, 0x12, on ? 0x02 : 0, on ? 0 : 0x02); // DC3
    else
        return false;
    return true;
}

//----------------------------------------
// Battery from the PMIC. Returns true when it set batteryLevelPercent / batteryVoltage.
//----------------------------------------
bool diyPowerBattery()
{
    TwoWire *w = diyWire2;
    if (!w || !diyPmicChip)
        return false;
    const uint8_t AXP = 0x34;
    if (diyPmicChip == 1)
    {
        int st = diyRegRead(w, AXP, 0x00); // PMU status 1: bit 3 battery present
        int hi = diyRegRead(w, AXP, 0x34), lo = diyRegRead(w, AXP, 0x35);
        int pct = diyRegRead(w, AXP, 0xA4);
        if (hi < 0 || lo < 0 || pct < 0)
            return false;
        batteryVoltage = (((hi & 0x3F) << 8) | lo) / 1000.0f; // VBAT ADC, 1 mV per LSB
        batteryLevelPercent = (st >= 0 && !(st & 0x08)) ? 0 : (pct > 100 ? 100 : pct);
        return true;
    }
    int hi = diyRegRead(w, AXP, 0x78), lo = diyRegRead(w, AXP, 0x79);
    if (hi < 0 || lo < 0)
        return false;
    batteryVoltage = ((hi << 4) | (lo & 0x0F)) * 1.1f / 1000.0f; // 12 bits, 1.1 mV per LSB
    return false; // percent from the voltage curve in diyBatteryUpdate()
}

//----------------------------------------
// Deep sleep with the rails off where the board allows it
//----------------------------------------
void diyPowerOff()
{
    if (settings.diyPowerType == DIY_POWER_HELTEC_VEXT)
        diyPowerPin(settings.diyPinPowerEnable, HIGH);
    if (diyWire2 && diyPmicChip == 1)
        diyRegBits(diyWire2, 0x34, 0x10, 0x01, 0); // AXP2101 PMU common config: software power off
    else if (diyWire2 && diyPmicChip == 2)
        diyRegBits(diyWire2, 0x34, 0x32, 0x80, 0); // AXP192 shut down
}
