#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>

class String : public std::string {
public:
    using std::string::string;
    String(const std::string& value) : std::string(value) {}
    bool startsWith(const String& prefix) const { return compare(0, prefix.size(), prefix) == 0; }
};
inline size_t strlcpy(char* destination, const char* source, size_t size) {
    size_t length = strlen(source);
    if (size) {
        size_t count = std::min(length, size - 1);
        memcpy(destination, source, count);
        destination[count] = '\0';
    }
    return length;
}
