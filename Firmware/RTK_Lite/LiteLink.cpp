/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteLink.cpp - the bridge ports: USB CDC, Bluetooth LE (Nordic UART Service), Bluetooth Classic
  SPP and an external Bluetooth module on a UART. Receiver output goes to every connected port;
  what a port receives goes to the receiver (RTCM, receiver commands) unless the port is in AT
  command mode ($$$, see LiteCommands.cpp).
    ESP32 / C3 / C6 : Arduino BLE (Bluedroid) NUS server; classic ESP32 adds BluetoothSerial SPP
    nRF52840        : Bluefruit BLEUart (+ BLE DFU service for over-the-air updates)
    Pico W / 2 W    : arduino-pico BLEServiceUART or SerialBT (one at a time, AT-BtMode)
    Pico            : HC-05 / HM-10 / BlueSMiRF on a PIO UART (AT-PinBtTx / AT-PinBtRx)
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"
#include <stdarg.h>

#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_BLE)
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#endif
#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_SPP)
#include <BluetoothSerial.h>
#endif
#if defined(LITE_MCU_NRF52) && defined(LITE_HAS_BLE)
#include <bluefruit.h>
#endif
#if defined(LITE_MCU_RP2040) && defined(LITE_HAS_BLE)
#include <BLE.h>
#endif
#if defined(LITE_MCU_RP2040) && defined(LITE_HAS_SPP)
#include <SerialBT.h>
#endif

LitePort *ports[LITE_MAX_PORTS];
int portCount = 0;

static const char *NUS_SERVICE = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
static const char *NUS_RX = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
static const char *NUS_TX = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

void LitePort::printf(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(buf) - 1)
        n = sizeof(buf) - 1;
    // Command replies are short: give a slow port a moment instead of dropping them
    const uint8_t *p = (const uint8_t *)buf;
    uint32_t t0 = millis();
    while (n > 0 && millis() - t0 < 200)
    {
        size_t w = write(p, n);
        p += w;
        n -= (int)w;
        if (n > 0)
        {
            poll();
            delay(1);
        }
    }
}

// Single-producer single-consumer byte ring (BLE callbacks run in the Bluetooth task)
class ByteRing
{
  public:
    explicit ByteRing(size_t n) : size(n), buf(new uint8_t[n]) {}
    size_t used() const
    {
        return (head + size - tail) % size;
    }
    size_t room() const
    {
        return size - 1 - used();
    }
    size_t put(const uint8_t *d, size_t n)
    {
        size_t k = 0;
        for (; k < n && room(); k++)
        {
            buf[head] = d[k];
            head = (head + 1) % size;
        }
        return k;
    }
    int get()
    {
        if (head == tail)
            return -1;
        uint8_t c = buf[tail];
        tail = (tail + 1) % size;
        return c;
    }
    size_t peek(uint8_t *d, size_t n) const
    {
        size_t u = used(), k = 0, t = tail;
        for (; k < n && k < u; k++, t = (t + 1) % size)
            d[k] = buf[t];
        return k;
    }
    void drop(size_t n)
    {
        tail = (tail + n) % size;
    }

  private:
    size_t size;
    uint8_t *buf;
    volatile size_t head = 0, tail = 0;
};

//----------------------------------------
// A port on an Arduino Stream with a software transmit ring: a burst of receiver output is queued
// whole and drained as fast as the stream accepts it (USB FIFOs and PIO / hardware UART FIFOs are
// much smaller than one epoch of NMEA). When the ring is full the whole chunk is dropped.
//----------------------------------------
class StreamPort : public LitePort
{
  public:
    StreamPort(const char *n, size_t txSize) : LitePort(n), tx(txSize) {}
    int available() override
    {
        return s ? s->available() : 0;
    }
    int read() override
    {
        return s ? s->read() : -1;
    }
    size_t write(const uint8_t *d, size_t n) override
    {
        if (!s || !connected() || tx.room() < n)
            return 0; // whole chunks only: a cut sentence is worse than a missing one
        return tx.put(d, n);
    }
    void poll() override
    {
        if (!s)
            return;
        if (!connected())
        {
            tx.drop(tx.used()); // no host: do not deliver stale data later
            return;
        }
        uint8_t chunk[64];
        for (int i = 0; i < 16 && tx.used(); i++)
        {
            int room = s->availableForWrite();
            if (room <= 0)
                break;
            size_t n = tx.peek(chunk, (size_t)room < sizeof(chunk) ? (size_t)room : sizeof(chunk));
            size_t w = s->write(chunk, n);
            tx.drop(w);
            if (w < n)
                break;
        }
    }

  protected:
    Stream *s = nullptr;
    ByteRing tx;
};

//----------------------------------------
// USB CDC (classic ESP32: the USB-UART bridge on UART0)
//----------------------------------------
class UsbPort : public StreamPort
{
  public:
    UsbPort() : StreamPort("USB", 4096) {}
    bool begin() override
    {
        Serial.begin(115200);
#if defined(LITE_MCU_ESP32) && ARDUINO_USB_CDC_ON_BOOT
        Serial.setTxTimeoutMs(0); // never block when no host is reading
#endif
        s = &Serial;
        return true;
    }
    bool connected() override
    {
        return (bool)Serial;
    }
};

//----------------------------------------
// ESP32 BLE NUS server
//----------------------------------------
#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_BLE)
class Esp32BlePort : public LitePort, public BLEServerCallbacks, public BLECharacteristicCallbacks
{
  public:
    Esp32BlePort() : LitePort("BLE"), rxRing(2048), txRing(4096) {}
    bool begin() override
    {
        BLEDevice::init(settings.btName);
        BLEDevice::setMTU(247);
        server = BLEDevice::createServer();
        server->setCallbacks(this);
        BLEService *svc = server->createService(NUS_SERVICE);
        tx = svc->createCharacteristic(NUS_TX, BLECharacteristic::PROPERTY_NOTIFY);
        tx->addDescriptor(new BLE2902());
        BLECharacteristic *rx = svc->createCharacteristic(
            NUS_RX, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
        rx->setCallbacks(this);
        svc->start();
        BLEAdvertising *adv = BLEDevice::getAdvertising();
        adv->addServiceUUID(NUS_SERVICE);
        adv->setScanResponse(true);
        BLEDevice::startAdvertising();
        return true;
    }
    void onConnect(BLEServer *) override
    {
        isConnected = true;
    }
    void onDisconnect(BLEServer *) override
    {
        isConnected = false;
        mtu = 23;
        restartAdvertising = true;
    }
    void onMtuChanged(BLEServer *, esp_ble_gatts_cb_param_t *param) override
    {
        mtu = param->mtu.mtu;
    }
    void onWrite(BLECharacteristic *c) override
    {
        String v = c->getValue();
        rxRing.put((const uint8_t *)v.c_str(), v.length());
    }
    bool connected() override
    {
        return isConnected;
    }
    int available() override
    {
        return (int)rxRing.used();
    }
    int read() override
    {
        return rxRing.get();
    }
    size_t write(const uint8_t *d, size_t n) override
    {
        if (!isConnected || txRing.room() < n)
            return 0;
        return txRing.put(d, n);
    }
    void poll() override
    {
        if (restartAdvertising)
        {
            restartAdvertising = false;
            delay(20);
            server->startAdvertising();
        }
        if (!isConnected || millis() - lastNotifyMs < 4)
            return;
        uint8_t chunk[244];
        size_t maxChunk = mtu > 3 ? mtu - 3 : 20;
        if (maxChunk > sizeof(chunk))
            maxChunk = sizeof(chunk);
        for (int i = 0; i < 2 && txRing.used(); i++)
        {
            size_t n = txRing.peek(chunk, maxChunk);
            tx->setValue(chunk, n);
            tx->notify();
            txRing.drop(n);
        }
        lastNotifyMs = millis();
    }
    void restart()
    {
        if (isConnected)
            server->disconnect(server->getConnId());
        restartAdvertising = true;
    }

  private:
    BLEServer *server = nullptr;
    BLECharacteristic *tx = nullptr;
    volatile bool isConnected = false;
    volatile bool restartAdvertising = false;
    volatile uint16_t mtu = 23;
    uint32_t lastNotifyMs = 0;
    ByteRing rxRing, txRing;
};
static Esp32BlePort *blePort = nullptr;
#endif

#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_SPP)
static BluetoothSerial espSerialBT;
class Esp32SppPort : public LitePort
{
  public:
    Esp32SppPort() : LitePort("SPP") {}
    bool begin() override
    {
        char name[32];
        snprintf(name, sizeof(name), "%s SPP", settings.btName);
        return espSerialBT.begin(name);
    }
    bool connected() override
    {
        return espSerialBT.hasClient();
    }
    int available() override
    {
        return espSerialBT.available();
    }
    int read() override
    {
        return espSerialBT.read();
    }
    size_t write(const uint8_t *d, size_t n) override
    {
        return connected() ? espSerialBT.write(d, n) : 0;
    }
};
#endif

//----------------------------------------
// nRF52840 Bluefruit BLEUart
//----------------------------------------
#if defined(LITE_MCU_NRF52) && defined(LITE_HAS_BLE)
static BLEUart bleuart(1024);
static BLEDfu bledfu;
static BLEDis bledis;
class Nrf52BlePort : public LitePort
{
  public:
    Nrf52BlePort() : LitePort("BLE") {}
    bool begin() override
    {
        Bluefruit.autoConnLed(false);
        Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);
        Bluefruit.begin();
        Bluefruit.setTxPower(4);
        Bluefruit.setName(settings.btName);
        bledfu.begin();
        bledis.setManufacturer("RTK Lite");
        bledis.setModel(LB_NAME);
        bledis.begin();
        bleuart.begin();
        bleuart.bufferTXD(true);
        Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
        Bluefruit.Advertising.addTxPower();
        Bluefruit.Advertising.addService(bleuart);
        Bluefruit.ScanResponse.addName();
        Bluefruit.Advertising.restartOnDisconnect(true);
        Bluefruit.Advertising.setInterval(32, 244);
        Bluefruit.Advertising.setFastTimeout(30);
        Bluefruit.Advertising.start(0);
        return true;
    }
    bool connected() override
    {
        return Bluefruit.connected() > 0 && bleuart.notifyEnabled();
    }
    int available() override
    {
        return bleuart.available();
    }
    int read() override
    {
        return bleuart.read();
    }
    size_t write(const uint8_t *d, size_t n) override
    {
        return connected() ? bleuart.write(d, n) : 0;
    }
    void poll() override
    {
        if (connected() && millis() - lastFlush > 15)
        {
            bleuart.flushTXD();
            lastFlush = millis();
        }
    }
    void restart()
    {
        uint16_t h = Bluefruit.connHandle();
        if (Bluefruit.connected())
            Bluefruit.disconnect(h);
    }

  private:
    uint32_t lastFlush = 0;
};
#endif

//----------------------------------------
// Pico W / Pico 2 W
//----------------------------------------
#if defined(LITE_MCU_RP2040) && defined(LITE_HAS_BLE)
static BLEServiceUART picoUart(1024, 1024);
class PicoBlePort : public LitePort
{
  public:
    PicoBlePort() : LitePort("BLE") {}
    bool begin() override
    {
        BLE.begin(settings.btName);
        BLE.server()->addService(&picoUart);
        BLE.startAdvertising();
        picoUart.setAutoflush(20);
        return true;
    }
    bool connected() override
    {
        return (bool)picoUart;
    }
    int available() override
    {
        return picoUart.available();
    }
    int read() override
    {
        return picoUart.read();
    }
    size_t write(const uint8_t *d, size_t n) override
    {
        return connected() ? picoUart.write(d, n) : 0;
    }
};
#endif
#if defined(LITE_MCU_RP2040) && defined(LITE_HAS_SPP)
class PicoSppPort : public LitePort
{
  public:
    PicoSppPort() : LitePort("SPP") {}
    bool begin() override
    {
        SerialBT.setName(settings.btName);
        SerialBT.begin();
        return true;
    }
    bool connected() override
    {
        return (bool)SerialBT;
    }
    int available() override
    {
        return SerialBT.available();
    }
    int read() override
    {
        return SerialBT.read();
    }
    size_t write(const uint8_t *d, size_t n) override
    {
        return connected() ? SerialBT.write(d, n) : 0;
    }
};
#endif

//----------------------------------------
// External Bluetooth module (HC-05, HM-10, BlueSMiRF) on a UART
//----------------------------------------
class UartBtPort : public StreamPort
{
  public:
    UartBtPort() : StreamPort("BT module", 2048) {}
    bool begin() override
    {
        s = uartOpen(UART_USER_BT, settings.btModuleBaud, settings.pinBtTx, settings.pinBtRx, 1024);
        return s != nullptr;
    }
    bool connected() override
    {
        return s != nullptr; // no STATE pin: assume a phone may be listening
    }
};

static void addPort(LitePort *p)
{
    if (portCount < LITE_MAX_PORTS && p->begin())
        ports[portCount++] = p;
}

void linksBegin()
{
    if (!settings.btName[0])
    {
        // "RTK Lite XXXX": the last digits of a unique id make several units easy to tell apart
        uint32_t id = 0;
#if defined(LITE_MCU_ESP32)
        id = (uint32_t)ESP.getEfuseMac();
#elif defined(LITE_MCU_NRF52)
        id = NRF_FICR->DEVICEID[0];
#elif defined(LITE_MCU_RP2040)
        const char *u = rp2040.getChipID();
        for (const char *p = u; *p; p++)
            id = id * 31 + *p;
#endif
        snprintf(settings.btName, sizeof(settings.btName), "RTK Lite %04X", (unsigned)(id & 0xFFFF));
    }
    addPort(new UsbPort());
    uint8_t mode = settings.btMode;
#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_BLE)
    if (mode == LITE_BT_BLE || mode == LITE_BT_BOTH)
    {
        blePort = new Esp32BlePort();
        addPort(blePort);
    }
#endif
#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_SPP)
    if (mode == LITE_BT_SPP || mode == LITE_BT_BOTH)
        addPort(new Esp32SppPort());
#endif
#if defined(LITE_MCU_NRF52) && defined(LITE_HAS_BLE)
    if (mode != LITE_BT_OFF)
        addPort(new Nrf52BlePort());
#endif
#if defined(LITE_MCU_RP2040) && (defined(LITE_HAS_BLE) || defined(LITE_HAS_SPP))
#if defined(LITE_HAS_BLE)
    if (mode == LITE_BT_BLE || mode == LITE_BT_BOTH)
        addPort(new PicoBlePort());
#endif
#if defined(LITE_HAS_SPP)
    if (mode == LITE_BT_SPP)
        addPort(new PicoSppPort());
#endif
#endif
#if !defined(LITE_HAS_BLE) && !defined(LITE_HAS_SPP)
    if (mode != LITE_BT_OFF && settings.pinBtRx >= 0)
        addPort(new UartBtPort());
#else
    if (settings.pinBtRx >= 0 && settings.pinBtTx >= 0)
        addPort(new UartBtPort()); // a module on a radio board is allowed too
#endif
}

void linksUpdate()
{
    bool bt = false, cfg = false;
    uint8_t buf[128];
    for (int i = 0; i < portCount; i++)
    {
        LitePort *p = ports[i];
        p->poll();
        int n = 0;
        while (n < (int)sizeof(buf) && p->available() > 0)
        {
            int c = p->read();
            if (c < 0)
                break;
            buf[n++] = (uint8_t)c;
        }
        if (n)
            commandsPortInput(p, buf, n);
        if (i > 0 && p->connected() && strcmp(p->name, "BT module"))
            bt = true;
        cfg |= p->commandMode;
    }
    status.btConnected = bt;
    status.configMode = cfg;
}

void linksWrite(const uint8_t *d, size_t n)
{
    for (int i = 0; i < portCount; i++)
    {
        LitePort *p = ports[i];
        if (p->commandMode || !p->connected())
            continue;
        if (i == 0 && !settings.usbGnss)
            continue;
        p->write(d, n);
    }
}

bool linksBluetoothConnected()
{
    return status.btConnected;
}

void linksRestartBluetooth()
{
#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_BLE)
    if (blePort)
        blePort->restart();
#endif
#if defined(LITE_MCU_NRF52) && defined(LITE_HAS_BLE)
    for (int i = 0; i < portCount; i++)
        if (!strcmp(ports[i]->name, "BLE"))
            ((Nrf52BlePort *)ports[i])->restart();
#endif
    statusMessage("Bluetooth restarted for pairing");
}
