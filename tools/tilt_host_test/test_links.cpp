// Host tests for DiyRtkCore/src/LinkCodecs.h against RFC 4648 vectors and the frames computed in
// research/proto2/LORA_RADIOS.md §2.1 / §2.2.
#include "LinkCodecs.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace diyrtk;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
int main()
{
    const char *v[][2] = {{"", ""}, {"f", "Zg=="}, {"fo", "Zm8="}, {"foo", "Zm9v"}, {"foob", "Zm9vYg=="}, {"fooba", "Zm9vYmE="}, {"foobar", "Zm9vYmFy"}};
    for (auto &t : v) {
        char e[32]; base64Encode((const uint8_t *)t[0], strlen(t[0]), e, sizeof(e)); CHECK(std::string(e) == t[1]);
        uint8_t d[32]; int n = base64Decode(t[1], strlen(t[1]), d, sizeof(d)); CHECK(n == (int)strlen(t[0]) && !memcmp(d, t[0], n));
    }
    uint8_t bin[256], back[256]; for (int i = 0; i < 256; i++) bin[i] = (uint8_t)i;
    char big[400]; base64Encode(bin, 180, big, sizeof(big)); CHECK(strlen(big) == 240);
    CHECK(base64Decode(big, strlen(big), back, sizeof(back)) == 180 && !memcmp(bin, back, 180));

    char req[400];
    CHECK(ntripRequest(req, sizeof(req), "MOUNT", "user", "pass", "RTKLite/1.0") > 0);
    CHECK(std::string(req) == "GET /MOUNT HTTP/1.0\r\nUser-Agent: NTRIP RTKLite/1.0\r\nAuthorization: Basic dXNlcjpwYXNz\r\n\r\n");
    ntripRequest(req, sizeof(req), "bldr_SparkFun1", "", "", "RTKLite/1.0");
    CHECK(std::string(req) == "GET /bldr_SparkFun1 HTTP/1.0\r\nUser-Agent: NTRIP RTKLite/1.0\r\nAccept: */*\r\nConnection: close\r\n\r\n");
    CHECK(ntripCheckResponse("ICY 200 OK\r\n") == NTRIP_RESPONSE_OK);
    CHECK(ntripCheckResponse("HTTP/1.1 200 OK\r\n") == NTRIP_RESPONSE_OK);
    CHECK(ntripCheckResponse("HTTP/1.1 401 Unauthorized\r\n") == NTRIP_RESPONSE_UNAUTHORIZED);
    CHECK(ntripCheckResponse("SOURCETABLE 200 OK\r\n") == NTRIP_RESPONSE_NO_MOUNT);
    CHECK(ntripCheckResponse("ICY") == NTRIP_RESPONSE_MORE);

    // E22 US-915: 115200 8N1, 62.5k air, 240 B, 22 dBm, transparent, channel 65 -> C0 00 09 00 00 00 E7 00 41 03 00 00
    uint8_t f[16]; size_t n = e22ConfigFrame(f, 0, 0, 115200, 7, 0, 0, 65, false, false);
    CHECK(n == 12 && std::vector<uint8_t>(f, f + 12) == (std::vector<uint8_t>{0xC0, 0x00, 0x09, 0x00, 0x00, 0x00, 0xE7, 0x00, 0x41, 0x03, 0x00, 0x00}));
    // E22 factory default 9600 / 2.4k / ch 0x17 -> REG0 0x62 as in the manual's default frame
    e22ConfigFrame(f, 0, 0, 9600, 2, 0, 0, 0x17, false, false); CHECK(f[6] == 0x62 && f[8] == 0x17);
    // E32 915: 115200, 19.2k, ch 0x0F, transparent, push-pull, FEC, 20 dBm -> C0 00 00 3D 0F 44
    n = e32ConfigFrame(f, 0, 115200, 5, 0x0F, false, true, 0);
    CHECK(n == 6 && std::vector<uint8_t>(f, f + 6) == (std::vector<uint8_t>{0xC0, 0x00, 0x00, 0x3D, 0x0F, 0x44}));

    int addr, len, rssi, snr; const char *data;
    CHECK(rylrParseRcv("+RCV=50,5,HELLO,-99,40\r\n", addr, data, len, rssi, snr) && addr == 50 && len == 5 && !strncmp(data, "HELLO", 5) && rssi == -99 && snr == 40);
    CHECK(rylrParseRcv("+RCV=50, 5, HELLO, -99, 40", addr, data, len, rssi, snr) && len == 5 && !strncmp(data, "HELLO", 5) && rssi == -99);
    CHECK(!rylrParseRcv("+RCV=50,9,HELLO,-99,40", addr, data, len, rssi, snr));
    char cmd[300]; uint8_t raw[3] = {0xD3, 0x00, 0x13};
    CHECK(rylrSendCommand(cmd, sizeof(cmd), 0, raw, 3) && std::string(cmd) == "AT+SEND=0,4,0wAT\r\n");
    printf(fails ? "%d link checks FAILED\n" : "all link checks passed\n", fails);
    return fails ? 1 : 0;
}
