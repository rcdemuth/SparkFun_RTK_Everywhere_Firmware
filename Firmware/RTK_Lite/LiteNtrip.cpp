/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteNtrip.cpp - Wi-Fi station and NTRIP client (ESP32-C3 / C6 / ESP32, Pico W, Pico 2 W).
  Request form and response checks follow RTK Everywhere NtripClient.ino (HTTP/1.0 GET, Basic
  auth, "200" = connected, SOURCETABLE = wrong mount point). The receiver's own (antenna) GGA is
  uploaded every 10 s when AT-NtripSendGga=1 (needed by VRS / nearest-base casters).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"

#if defined(LITE_HAS_WIFI)
#include <LinkCodecs.h>
#include <WiFi.h>

enum NtripState
{
    NS_OFF,
    NS_WAIT_WIFI,
    NS_CONNECT,
    NS_WAIT_RESPONSE,
    NS_STREAMING,
    NS_BACKOFF,
    NS_STOPPED,
};
static NtripState ns = NS_OFF;
static WiFiClient client;
static uint32_t nsTimer = 0, backoffMs = 5000, lastGgaSentMs = 0, lastDataMs = 0;
static char response[96];
static size_t responseLen = 0;
static bool wifiStarted = false;
static bool wifiWanted = true;

static void wifiStart()
{
    if (!settings.wifiSsid[0] || wifiStarted)
        return;
    WiFi.mode(WIFI_STA);
#if defined(LITE_MCU_RP2040)
    WiFi.beginNoBlock(settings.wifiSsid, settings.wifiPassword);
#else
    WiFi.begin(settings.wifiSsid, settings.wifiPassword);
#endif
    wifiStarted = true;
    statusMessage("Wi-Fi: joining %s", settings.wifiSsid);
}

static void wifiStop()
{
    client.stop();
    WiFi.disconnect();
    wifiStarted = false;
    status.wifiConnected = false;
}

void wifiToggle()
{
    wifiWanted = !wifiWanted;
    if (wifiWanted)
        wifiStart();
    else
        wifiStop();
    statusMessage("Wi-Fi %s", wifiWanted ? "on" : "off");
}

void ntripBegin()
{
    snprintf(status.ntripText, sizeof(status.ntripText), "off");
    if (!settings.wifiSsid[0])
        return;
    wifiStart();
    if (settings.ntripEnable && settings.ntripMount[0] && settings.ntripHost[0])
        ns = NS_WAIT_WIFI;
}

static void backoff(const char *why)
{
    client.stop();
    snprintf(status.ntripText, sizeof(status.ntripText), "%s, retry %lus", why, (unsigned long)(backoffMs / 1000));
    status.ntripConnected = false;
    nsTimer = millis();
    ns = NS_BACKOFF;
}

void ntripUpdate()
{
    if (wifiStarted)
        status.wifiConnected = (WiFi.status() == WL_CONNECTED);
    if (!wifiWanted)
        return;

    switch (ns)
    {
    case NS_OFF:
    case NS_STOPPED:
        return;
    case NS_WAIT_WIFI:
        snprintf(status.ntripText, sizeof(status.ntripText), "waiting for Wi-Fi");
        if (status.wifiConnected)
            ns = NS_CONNECT;
        return;
    case NS_CONNECT: {
        snprintf(status.ntripText, sizeof(status.ntripText), "connecting");
        // connect() blocks for up to the timeout; the receiver UART buffer covers it
#if defined(LITE_MCU_ESP32)
        bool ok = client.connect(settings.ntripHost, settings.ntripPort, 3000);
#else
        client.setTimeout(3000);
        bool ok = client.connect(settings.ntripHost, settings.ntripPort);
#endif
        if (!ok)
        {
            backoff("caster unreachable");
            return;
        }
        char req[400];
        char agent[48];
        snprintf(agent, sizeof(agent), "SparkFun_RTK_Lite_%s", LITE_VERSION);
        int n = diyrtk::ntripRequest(req, sizeof(req), settings.ntripMount, settings.ntripUser, settings.ntripPassword,
                                     agent);
        if (n <= 0)
        {
            ns = NS_STOPPED;
            snprintf(status.ntripText, sizeof(status.ntripText), "request too long");
            return;
        }
        client.write((const uint8_t *)req, n);
        responseLen = 0;
        nsTimer = millis();
        ns = NS_WAIT_RESPONSE;
        return;
    }
    case NS_WAIT_RESPONSE: {
        while (client.available() && responseLen < sizeof(response) - 1)
        {
            response[responseLen++] = (char)client.read();
            response[responseLen] = 0;
            if (strstr(response, "\r\n"))
                break;
        }
        diyrtk::NtripResponse r = diyrtk::ntripCheckResponse(response);
        if (r == diyrtk::NTRIP_RESPONSE_MORE && responseLen < sizeof(response) - 1)
        {
            if (millis() - nsTimer > 10000)
                backoff("no response");
            return;
        }
        if (r == diyrtk::NTRIP_RESPONSE_OK)
        {
            ns = NS_STREAMING;
            status.ntripConnected = true;
            backoffMs = 5000;
            lastDataMs = millis();
            lastGgaSentMs = 0;
            snprintf(status.ntripText, sizeof(status.ntripText), "connected %s", settings.ntripMount);
            statusMessage("NTRIP: connected to %s/%s", settings.ntripHost, settings.ntripMount);
            return;
        }
        client.stop();
        const char *why = r == diyrtk::NTRIP_RESPONSE_UNAUTHORIZED ? "bad user/password"
                          : r == diyrtk::NTRIP_RESPONSE_NO_MOUNT   ? "mount point not found"
                          : r == diyrtk::NTRIP_RESPONSE_BANNED     ? "caster refused (banned)"
                                                                  : "caster error";
        snprintf(status.ntripText, sizeof(status.ntripText), "%s", why);
        statusMessage("NTRIP: %s", why);
        ns = NS_STOPPED; // needs a settings change and reboot
        return;
    }
    case NS_STREAMING: {
        if (!client.connected() || !status.wifiConnected)
        {
            backoff("disconnected");
            return;
        }
        uint8_t buf[256];
        int guard = 0;
        while (client.available() && guard++ < 8)
        {
            int n = client.read(buf, sizeof(buf));
            if (n <= 0)
                break;
            gnssWrite(buf, n, "NTRIP");
            lastDataMs = millis();
        }
        if (millis() - lastDataMs > 15000)
        {
            backoff("no data");
            return;
        }
        if (settings.ntripSendGga && millis() - lastGgaSentMs > 10000)
        {
            char gga[128];
            if (gnssLatestGga(gga, sizeof(gga)))
            {
                client.write((const uint8_t *)gga, strlen(gga));
                lastGgaSentMs = millis();
            }
        }
        return;
    }
    case NS_BACKOFF:
        if (millis() - nsTimer > backoffMs)
        {
            backoffMs = backoffMs < 60000 ? backoffMs * 2 : 60000;
            ns = status.wifiConnected ? NS_CONNECT : NS_WAIT_WIFI;
        }
        return;
    }
}

#else
void ntripBegin()
{
    snprintf(status.ntripText, sizeof(status.ntripText), "not on this board");
}
void ntripUpdate() {}
void wifiToggle() {}
#endif
