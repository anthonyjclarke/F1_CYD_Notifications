#pragma once
#include "Arduino.h"
#include <map>

static std::map<std::string, std::map<std::string, std::string>> fakeNvs;
static bool fakeNvsOpen = true, fakeNvsWrite = true, fakeNvsRemove = true;
static bool fakeNvsCorruptWrites = false;
class Preferences {
    std::string name_;
public:
    bool begin(const char* name, bool) { name_ = name; return fakeNvsOpen; }
    void end() {}
    String getString(const char* key, const char* fallback) {
        auto found = fakeNvs[name_].find(key);
        return found == fakeNvs[name_].end() ? String(fallback) : String(found->second);
    }
    size_t putString(const char* key, const char* value) {
        if (!fakeNvsWrite) return 0;
        fakeNvs[name_][key] = fakeNvsCorruptWrites ? "corrupt" : value;
        return strlen(value);
    }
    bool isKey(const char* key) { return fakeNvs[name_].count(key); }
    bool remove(const char* key) {
        if (!fakeNvsRemove) return false;
        return fakeNvs[name_].erase(key) != 0;
    }
};
