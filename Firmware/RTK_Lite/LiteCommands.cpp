/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteCommands.cpp - BlueSMiRF-style escape sequence and AT command set on every port.

  Escape: EscapeCharacter (default '$') sent EscapeCount times (default 3) after EscapeGuardMs
  (default 1000 ms) of silence from that port. The port answers "OK" and stops carrying receiver
  data until ATX. The idea and the AT / AT-Name=value / AT-Name? style follow SparkFun's
  BlueSMiRF v2 firmware (MIT licence, see docs/RTK_LITE.md "Provenance"); the code is new.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"
#include "LiteSettingsTable.h"
#include <stdarg.h>

static void reboot()
{
    delay(200);
#if defined(LITE_MCU_ESP32)
    ESP.restart();
#elif defined(LITE_MCU_RP2040)
    rp2040.reboot();
#elif defined(LITE_MCU_NRF52)
    NVIC_SystemReset();
#endif
}

void logPrintf(const char *fmt, ...)
{
    char buf[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    for (int i = 0; i < portCount; i++)
    {
        LitePort *p = ports[i];
        // USB gets log lines unless it carries receiver data to a PC program (then only in debug)
        bool usbLog = (i == 0) && (!settings.usbGnss || settings.debug);
        if (p->connected() && (p->commandMode || usbLog))
            p->write((const uint8_t *)buf, strlen(buf));
    }
}

void statusMessage(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(status.lastMessage, sizeof(status.lastMessage), fmt, ap);
    va_end(ap);
    status.lastMessageMs = millis();
    logPrintf("%s\r\n", status.lastMessage);
}

static void printList(LitePort *p, const char *title, const char *const *names, int count)
{
    p->printf("%s:\r\n", title);
    for (int i = 0; i < count; i++)
        p->printf("  %2d  %s\r\n", i, names[i]);
}

static const char *const buttonNames[] = {"None", "Power / sleep", "Menu next", "Menu previous", "Menu select",
                                          "Menu back", "Rover <-> base", "Bluetooth mode", "Bluetooth pairing",
                                          "Firmware update", "Mark waypoint", "Restart tilt alignment",
                                          "Wi-Fi on/off", "Display backlight", "Restart base survey"};
static const char *const ledNames[] = {"None", "Power / battery", "Bluetooth", "RTK fix", "Corrections",
                                       "Rover / base", "Base caster", "SD logging", "Wi-Fi", "Heartbeat", "Tilt"};

static void printHelp(LitePort *p)
{
    p->print("RTK Lite commands (end each line with Enter):\r\n"
             "  AT              OK\r\n"
             "  AT? / AT-Help   this list\r\n"
             "  ATA / AT-All    all settings (AT-Name=value form)\r\n"
             "  AT-Name?        one setting, e.g. AT-GnssType?\r\n"
             "  AT-Name=value   change a setting, e.g. AT-GnssType=2, AT-PinGnssTx=17, AT-NtripHost=rtk2go.com\r\n"
             "  ATW / AT-Save   store the settings in flash\r\n"
             "  ATZ / AT-Reboot restart (settings marked [R] apply after a restart)\r\n"
             "  ATF / AT-Factory  factory settings for this board, saved\r\n"
             "  ATI / AT-Info   firmware, board, compiled features\r\n"
             "  ATS / AT-Status fix, accuracy, tilt, links, battery\r\n"
             "  AT-List=Gnss|Imu|Display|Lora|Button|Led   numbers for the type settings\r\n"
             "  AT-GnssSetup    send the receiver setup script now\r\n"
             "  AT-GnssSend=... send one line to the receiver ($... gets a checksum)\r\n"
             "  AT-GnssReset    pulse the receiver reset pin\r\n"
             "  AT-ZeroTilt     restart tilt alignment\r\n"
             "  ATP / AT-Pair   restart Bluetooth so a new phone can connect\r\n"
             "  ATX / AT-Exit   leave command mode\r\n");
}

static void printAll(LitePort *p)
{
    char v[200];
    for (int i = 0; i < settingCount; i++)
    {
        const SettingEntry &e = settingTable[i];
        settingFormat(&e, v, sizeof(v));
        p->printf("AT-%s=%s%s\r\n", e.name, v, (e.flags & SF_REBOOT) ? "  [R]" : "");
    }
}

static void printInfo(LitePort *p)
{
    p->printf("RTK Lite %s, built %s %s\r\n", LITE_VERSION, __DATE__, __TIME__);
    p->printf("Board: %s (%s), MCU %s\r\n", LB_NAME, LB_ID, LITE_MCU_NAME);
    p->print("Compiled in:");
#if defined(LITE_HAS_BLE)
    p->print(" BLE-NUS");
#endif
#if defined(LITE_HAS_SPP)
    p->print(" SPP");
#endif
#if defined(LITE_HAS_WIFI)
    p->print(" Wi-Fi");
#endif
#if defined(LITE_HAS_NTRIP)
    p->print(" NTRIP-client");
#endif
#if defined(LITE_HAS_LORA)
    p->print(" LoRa");
#endif
#if defined(LITE_HAS_TILT)
    p->print(" Tilt");
#endif
#if defined(LITE_HAS_U8G2)
    p->print(" OLED");
#endif
#if defined(LITE_HAS_LCD)
    p->print(" LCD1602");
#endif
#if defined(LITE_HAS_EPD)
    p->print(" E-paper");
#endif
#if defined(LITE_HAS_TFT)
    p->print(" TFT");
#endif
#if defined(LITE_HAS_NEOPIXEL)
    p->print(" NeoPixel");
#endif
    p->print("\r\n");
#if defined(LITE_MCU_ESP32)
    p->printf("Free heap %u bytes (min %u)\r\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap());
#elif defined(LITE_MCU_RP2040)
    p->printf("Free heap %d bytes\r\n", rp2040.getFreeHeap());
#elif defined(LITE_MCU_NRF52)
    p->printf("Free heap %d bytes\r\n", (int)dbgHeapFree());
#endif
    p->printf("Spare UART: %s\r\n", uartOwnerName());
}

static void printStatus(LitePort *p)
{
    const diytilt::GnssSnapshot &s = gnssTap.s;
    p->printf("GNSS: %s at %lu baud, %s, %u SV, HDOP %.1f\r\n", status.gnssAlive ? "online" : "no data",
              (unsigned long)status.gnssBaud, gnssFixText(s.quality), s.satellites, s.hdop);
    if (s.ggaValid)
        p->printf("Position %.8f %.8f, %.3f m MSL (geoid %.3f)\r\n", s.latDeg, s.lonDeg, s.altMsl, s.geoidSep);
    if (s.gstValid)
        p->printf("Accuracy (1 sigma): lat %.3f lon %.3f alt %.3f m\r\n", s.sigmaLat, s.sigmaLon, s.sigmaAlt);
    p->printf("Mode: %s. Corrections in: %lu bytes, last from %s %lu s ago\r\n",
              settings.gnssMode == LITE_MODE_BASE ? "base" : "rover", (unsigned long)status.rtcmToGnss,
              status.correctionSource ? status.correctionSource : "-",
              status.lastRtcmToGnssMs ? (unsigned long)((millis() - status.lastRtcmToGnssMs) / 1000) : 0UL);
    p->printf("Tilt: %s\r\n", status.tiltText[0] ? status.tiltText : "off");
    p->printf("Bluetooth: %s\r\n", status.btConnected ? "connected" : "waiting");
#if defined(LITE_HAS_WIFI)
    p->printf("Wi-Fi: %s, NTRIP: %s\r\n", status.wifiConnected ? "connected" : "off", status.ntripText);
#endif
#if defined(LITE_HAS_LORA)
    p->printf("LoRa: %s (tx %lu, rx %lu packets)\r\n", status.loraText, (unsigned long)status.loraPacketsTx,
              (unsigned long)status.loraPacketsRx);
#endif
    if (status.batteryPercent >= 0)
        p->printf("Battery: %.2f V, %d %%\r\n", status.batteryV, status.batteryPercent);
    if (status.lastMessage[0])
        p->printf("Last message: %s\r\n", status.lastMessage);
}

static bool isCmd(const char *c, const char *shortForm, const char *longForm)
{
    return (shortForm && !strcasecmp(c, shortForm)) || (longForm && !strcasecmp(c, longForm));
}

static void execute(LitePort *p, char *c)
{
    while (*c == ' ')
        c++;
    size_t l = strlen(c);
    while (l && (c[l - 1] == ' '))
        c[--l] = 0;
    if (!l)
        return;
    if (strncasecmp(c, "AT", 2))
    {
        p->print("ERROR (commands start with AT)\r\n");
        return;
    }
    if (isCmd(c, "AT", nullptr))
        p->print("OK\r\n");
    else if (isCmd(c, "AT?", "AT-?") || isCmd(c, "AT-Help", nullptr))
        printHelp(p);
    else if (isCmd(c, "ATA", "AT-All"))
        printAll(p);
    else if (isCmd(c, "ATI", "AT-Info"))
        printInfo(p);
    else if (isCmd(c, "ATS", "AT-Status"))
        printStatus(p);
    else if (isCmd(c, "ATW", "AT-Save"))
        p->print(settingsSave() ? "OK saved\r\n" : "ERROR saving\r\n");
    else if (isCmd(c, "ATZ", "AT-Reboot"))
    {
        p->print("OK rebooting\r\n");
        reboot();
    }
    else if (isCmd(c, "ATF", "AT-Factory"))
    {
        settingsDefaults(settings);
        p->print(settingsSave() ? "OK factory settings saved, AT-Reboot to apply\r\n" : "ERROR saving\r\n");
    }
    else if (isCmd(c, "ATX", "AT-Exit"))
    {
        p->print("OK\r\n");
        p->commandMode = false;
    }
    else if (isCmd(c, "ATP", "AT-Pair"))
    {
        linksRestartBluetooth();
        p->print("OK\r\n");
    }
    else if (isCmd(c, "AT-GnssSetup", nullptr))
        p->printf("OK %d commands sent\r\n", gnssRunSetup(true));
    else if (isCmd(c, "AT-GnssReset", nullptr))
    {
        gnssReset();
        p->print(settings.pinGnssReset >= 0 ? "OK\r\n" : "ERROR no reset pin\r\n");
    }
    else if (isCmd(c, "AT-ZeroTilt", nullptr))
    {
#if defined(LITE_HAS_TILT)
        tiltRestart();
        p->print("OK\r\n");
#else
        p->print("ERROR tilt not compiled\r\n");
#endif
    }
    else if (!strncasecmp(c, "AT-GnssSend=", 12))
    {
        gnssSendLine(c + 12);
        p->print("OK\r\n");
    }
    else if (!strncasecmp(c, "AT-List=", 8))
    {
        const char *w = c + 8;
        if (!strcasecmp(w, "Gnss"))
            printList(p, "GnssType", diyGnssTypeNames, DIY_GNSS_TYPE_MAX);
        else if (!strcasecmp(w, "Imu"))
            printList(p, "ImuType", diyImuTypeNames, DIY_IMU_TYPE_MAX);
        else if (!strcasecmp(w, "Display"))
            printList(p, "DisplayType", diyDisplayTypeNames, DIY_DISPLAY_TYPE_MAX);
        else if (!strcasecmp(w, "Lora"))
            printList(p, "LoraType", diyLoraTypeNames, DIY_LORA_TYPE_MAX);
        else if (!strcasecmp(w, "Button"))
            printList(p, "ButtonFunction", buttonNames, DIY_BTN_FUNC_MAX);
        else if (!strcasecmp(w, "Led"))
            printList(p, "LedFunction", ledNames, DIY_LED_FUNC_MAX);
        else
            p->print("ERROR: AT-List=Gnss|Imu|Display|Lora|Button|Led\r\n");
    }
    else if (!strncasecmp(c, "AT-", 3) || !strncasecmp(c, "AT+", 3))
    {
        char *name = c + 3;
        char *eq = strchr(name, '=');
        bool query = !eq && l > 3 && c[l - 1] == '?';
        if (query)
            c[l - 1] = 0;
        if (eq)
            *eq = 0;
        const SettingEntry *e = settingFind(name);
        if (!e)
        {
            p->printf("ERROR unknown setting '%s' (ATA lists them)\r\n", name);
            return;
        }
        char v[200];
        if (eq)
        {
            if (!settingSet(e, eq + 1))
            {
                p->printf("ERROR bad value for %s\r\n", e->name);
                return;
            }
            settingFormat(e, v, sizeof(v));
            p->printf("OK %s=%s%s\r\n", e->name, v, (e->flags & SF_REBOOT) ? " (AT-Save, AT-Reboot to apply)" : "");
        }
        else
        {
            settingFormat(e, v, sizeof(v));
            p->printf("%s=%s\r\n", e->name, v);
        }
    }
    else
        p->print("ERROR (AT? for help)\r\n");
}

static void enterCommandMode(LitePort *p)
{
    p->commandMode = true;
    p->cmdLen = 0;
    p->cmdModeMs = millis();
    p->print("\r\nOK\r\nRTK Lite command mode on ");
    p->print(p->name);
    p->print(". AT? for help, ATX to leave.\r\n");
}

void commandsPortInput(LitePort *p, const uint8_t *d, size_t n)
{
    uint8_t fwd[160];
    size_t f = 0;
    const char esc = (char)settings.escapeCharacter;
    auto flushFwd = [&]() {
        if (f)
            gnssWrite(fwd, f, p->name);
        f = 0;
    };
    for (size_t i = 0; i < n; i++)
    {
        char c = (char)d[i];
        uint32_t now = millis();
        if (p->commandMode)
        {
            p->cmdModeMs = now;
            if (c == '\r' || c == '\n')
            {
                if (p->cmdLen)
                {
                    p->print("\r\n");
                    p->cmd[p->cmdLen] = 0;
                    p->cmdLen = 0;
                    execute(p, p->cmd);
                }
            }
            else if (c == 8 || c == 127)
            {
                if (p->cmdLen)
                {
                    p->cmdLen--;
                    p->print("\b \b");
                }
            }
            else if (c >= 0x20 && p->cmdLen < sizeof(p->cmd) - 1)
            {
                p->cmd[p->cmdLen++] = c;
                p->write((const uint8_t *)&c, 1); // echo
            }
            continue;
        }
        // Data mode: look for the escape sequence after a quiet period
        if (c == esc && (p->escapeSeen > 0 || now - p->lastRxMs >= settings.escapeGuardMs))
        {
            p->escapeSeen++;
            p->escapeMs = now;
            if (p->escapeSeen >= settings.escapeCount)
            {
                p->escapeSeen = 0;
                flushFwd();
                enterCommandMode(p);
            }
            continue;
        }
        // Not an escape: release any held escape characters, then this byte
        while (p->escapeSeen)
        {
            p->escapeSeen--;
            if (f == sizeof(fwd))
                flushFwd();
            fwd[f++] = (uint8_t)esc;
        }
        if (f == sizeof(fwd))
            flushFwd();
        fwd[f++] = (uint8_t)c;
        p->lastRxMs = now;
    }
    flushFwd();
}

void commandsUpdate()
{
    for (int i = 0; i < portCount; i++)
    {
        LitePort *p = ports[i];
        // Leave command mode after 5 minutes without input, or when the link dropped
        if (p->commandMode && (millis() - p->cmdModeMs > 300000 || !p->connected()))
            p->commandMode = false;
    }
}
