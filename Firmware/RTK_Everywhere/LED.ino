/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
LED.ino
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

void gnssStatusLedOn()
{
    if (pin_gnssStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_gnssStatusLED, HIGH);
}

void gnssStatusLedOff()
{
    if (pin_gnssStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_gnssStatusLED, LOW);
}

void gnssStatusLedBlink()
{
    if (pin_gnssStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_gnssStatusLED, !digitalRead(pin_gnssStatusLED));
}

// DIY builder: some boards (CYD RGB LED) are active low
static inline uint8_t bluetoothLedLevel(bool on)
{
    bool activeLow = (productVariant == RTK_DIY) && settings.diyStatusLedActiveLow;
    return (on != activeLow) ? HIGH : LOW;
}

void bluetoothLedOn()
{
    if (pin_bluetoothStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_bluetoothStatusLED, bluetoothLedLevel(true));
}

void bluetoothLedOff()
{
    if (pin_bluetoothStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_bluetoothStatusLED, bluetoothLedLevel(false));
}

void bluetoothLedBlink()
{
    if (pin_bluetoothStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_bluetoothStatusLED, !digitalRead(pin_bluetoothStatusLED));
}

void baseStatusLedOn()
{
    if (pin_baseStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_baseStatusLED, HIGH);
}

void baseStatusLedOff()
{
    if (pin_baseStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_baseStatusLED, LOW);
}

void pinDebugOn()
{
    if (pin_debug != PIN_UNDEFINED)
        digitalWrite(pin_debug, HIGH);
}

void pinDebugOff()
{
    if (pin_debug != PIN_UNDEFINED)
        digitalWrite(pin_debug, LOW);
}

void baseStatusLedBlink()
{
    if (pin_baseStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_baseStatusLED, !digitalRead(pin_baseStatusLED));
}

void batteryStatusLedOn()
{
    if (pin_batteryStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_batteryStatusLED, HIGH);
}

void batteryStatusLedOff()
{
    if (pin_batteryStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_batteryStatusLED, LOW);
}

void batteryStatusLedBlink()
{
    if (pin_batteryStatusLED != PIN_UNDEFINED)
        digitalWrite(pin_batteryStatusLED, !digitalRead(pin_batteryStatusLED));
}
