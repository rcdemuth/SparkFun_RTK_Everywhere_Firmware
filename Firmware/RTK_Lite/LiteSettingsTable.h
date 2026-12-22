// LiteSettingsTable.h - setting table used by the AT commands (LiteSettings.cpp, LiteCommands.cpp)
#pragma once
#include <stddef.h>
#include <stdint.h>

enum SettingType : uint8_t
{
    ST_U8,
    ST_I8,
    ST_U16,
    ST_I16,
    ST_U32,
    ST_FLOAT,
    ST_BOOL,
    ST_STRING,
    ST_CHAR,
    ST_PIN,
};

enum SettingFlags : uint8_t
{
    SF_REBOOT = 1, // Takes effect after AT-Save and AT-Reboot
    SF_SECRET = 2, // Printed as ********
};

struct SettingEntry
{
    const char *name;
    const char *alias; // RTK Everywhere name, or nullptr
    uint8_t type;
    void *ptr;
    size_t size;
    float min, max;
    uint8_t flags;
};

extern const SettingEntry settingTable[];
extern const int settingCount;
const SettingEntry *settingFind(const char *name);
bool settingSet(const SettingEntry *e, const char *value);
void settingFormat(const SettingEntry *e, char *out, size_t n);
