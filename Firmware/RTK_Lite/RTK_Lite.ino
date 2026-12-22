/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  RTK Lite - a small DIY RTK rover / base controller for boards that cannot run RTK Everywhere
  (ESP32-C3, ESP32-C6, RP2040, RP2350, nRF52840; also builds for a classic ESP32).

  It is a BlueSMiRF-style bridge grown into an RTK controller:
    receiver UART <-> USB CDC and Bluetooth (BLE Nordic UART / SPP / external module), corrections
    from the phone, an NTRIP caster (Wi-Fi) or a LoRa link into the receiver, the receiver set up
    for every DIY_GNSS_* family, survey-pole tilt (PoleTiltEkf) spliced into the outgoing NMEA,
    a status screen, buttons, LEDs, and AT commands after "$$$" on any port.
  Shared, host-tested code lives in Firmware/libraries/DiyRtkCore. Build: tools/build_lite.sh.
  Documentation: docs/RTK_LITE.md.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"

LiteStatus status;

#if defined(LITE_MCU_ESP32) && defined(CONFIG_IDF_TARGET_ESP32)
// tools/setup-toolchain.sh installs SparkFun's patched libmbedcrypto for the classic ESP32 (RTK
// Everywhere shares that core). It reads this flag (PSRAM allocation); RTK Lite has no PSRAM.
bool RTK_CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC = false;
#endif

void liteYield()
{
    static bool inside = false;
    if (inside)
        return;
    inside = true;
    gnssUpdate();
    linksUpdate();
    inside = false;
}

void setup()
{
#if defined(LITE_BOARD_LILYGO_T_ECHO)
    // The pca10056 variant drives P0.13-P0.16 as LED outputs before setup(). On the T-Echo P0.15 is
    // a no-connect net and P0.16 the RTC's open-drain interrupt: release them (docs/RTK_LITE.md).
    pinMode(15, INPUT);
    pinMode(16, INPUT);
#endif
    memset(&status, 0, sizeof(status));
    status.batteryPercent = -1;
    settingsDefaults(settings);
    bool loaded = settingsLoad();

    linksBegin(); // USB first so the start-up messages are visible
    delay(200);
    statusMessage("RTK Lite %s on %s (%s), settings %s", LITE_VERSION, LB_NAME, LITE_MCU_NAME,
                  loaded ? "loaded" : "default");
    if (portCount && !(!settings.usbGnss || settings.debug)) // statusMessage skipped USB: say hello once
        ports[0]->printf("\r\nRTK Lite %s on %s. Send $$$ for AT commands.\r\n", LITE_VERSION, LB_ID);
    ioBegin();
    gnssBegin();
    tiltBegin();
    displayBegin();
    loraBegin();
    ntripBegin();
}

void loop()
{
    gnssUpdate();
    linksUpdate();
    commandsUpdate();
    tiltUpdate();
    loraUpdate();
    ntripUpdate();
    ioUpdate();
    displayUpdate();
#if !defined(LITE_MCU_RP2040)
    delay(1); // let the Bluetooth / Wi-Fi tasks and the idle task run
#endif
}
