/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
DiyNmea.ino  (DIY builder fork)

  Shared NMEA tap for RTK_DIY: processUart1Message() hands every NMEA and Unicore '#' sentence
  here. GNSS_Generic reads position/fix/time from it and DiyTilt reads GNSS observations.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#if defined(COMPILE_GNSS_GENERIC) || defined(COMPILE_DIY_TILT)

diytilt::NmeaTap diyTap;
uint32_t diyTapLastGgaMs = 0;
static SemaphoreHandle_t diyTapMutex = nullptr;

static bool diyTapTake()
{
    if (diyTapMutex == nullptr)
        diyTapMutex = xSemaphoreCreateMutex();
    return (diyTapMutex != nullptr) && (xSemaphoreTake(diyTapMutex, pdMS_TO_TICKS(20)) == pdTRUE);
}

void diyTapInit()
{
    if (diyTapMutex == nullptr)
        diyTapMutex = xSemaphoreCreateMutex();
}

void diyNmeaTap(const char *sentence, int length)
{
    int changed = 0;
    if (diyTapTake())
    {
        changed = diyTap.feed(sentence, length);
        xSemaphoreGive(diyTapMutex);
    }
    if (changed & 1)
        diyTapLastGgaMs = millis();

#ifdef COMPILE_DIY_TILT
    if (changed && present.imu_diy)
        diyTiltGnssEvent(changed);
#endif
}

// Copy of the latest snapshot, safe from any task
void diyTapSnapshot(diytilt::GnssSnapshot *out)
{
    if (diyTapTake())
    {
        *out = diyTap.s;
        xSemaphoreGive(diyTapMutex);
    }
}

#endif
