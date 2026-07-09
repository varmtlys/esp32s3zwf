#pragma once

#include <string>
#include <cstring>
#include <cstdlib>
#include <stdexcept>
#include <cJSON.h>

class String {
    std::string s;
public:
    String() {}
    String(const char* c) : s(c ? c : "") {}
    String(const std::string& str) : s(str) {}
    String(const String& other) : s(other.s) {}

    const char* c_str() const { return s.c_str(); }
    int length() const { return (int)s.length(); }
    bool isEmpty() const { return s.empty(); }

    char charAt(int i) const { return s[i]; }
    char operator[](int i) const { return s[i]; }

    float toFloat() const {
        try { return std::stof(s); } catch (...) { return 0.0f; }
    }
    int toInt() const {
        try { return std::stoi(s); } catch (...) { return 0; }
    }

    int indexOf(char c) const {
        auto p = s.find(c);
        return p == std::string::npos ? -1 : (int)p;
    }
    int indexOf(const char* sub) const {
        auto p = s.find(sub);
        return p == std::string::npos ? -1 : (int)p;
    }
    int indexOf(const char* sub, int from) const {
        if (from < 0 || from >= (int)s.length()) return -1;
        auto p = s.find(sub, from);
        return p == std::string::npos ? -1 : (int)p;
    }
    int indexOf(char c, int from) const {
        if (from < 0 || from >= (int)s.length()) return -1;
        auto p = s.find(c, from);
        return p == std::string::npos ? -1 : (int)p;
    }

    String substring(int from) const {
        if (from < 0) from = 0;
        if (from >= (int)s.length()) return String("");
        return String(s.substr(from));
    }
    String substring(int from, int to) const {
        if (from < 0) from = 0;
        if (to > (int)s.length()) to = (int)s.length();
        if (from >= to) return String("");
        return String(s.substr(from, to - from));
    }

    void replace(const char* find, const char* repl) {
        std::string f(find), r(repl);
        if (f.empty()) return;
        size_t pos = 0;
        while ((pos = s.find(f, pos)) != std::string::npos) {
            s.replace(pos, f.length(), r);
            pos += r.length();
        }
    }
    void trim() {
        size_t start = 0;
        while (start < s.length() && (s[start] == ' ' || s[start] == '\t' ||
               s[start] == '\r' || s[start] == '\n')) start++;
        size_t end = s.length();
        while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' ||
               s[end - 1] == '\r' || s[end - 1] == '\n')) end--;
        s = s.substr(start, end - start);
    }

    bool startsWith(const char* p) const { return s.rfind(p, 0) == 0; }
    bool endsWith(const char* p) const {
        size_t plen = strlen(p);
        return s.length() >= plen && s.compare(s.length() - plen, plen, p) == 0;
    }

    String& operator=(const char* c) { s = c ? c : ""; return *this; }
    String& operator=(const String& other) { s = other.s; return *this; }

    bool operator==(const String& o) const { return s == o.s; }
    bool operator==(const char* o) const { return s == (o ? o : ""); }
    bool operator!=(const String& o) const { return s != o.s; }
    bool operator!=(const char* o) const { return s != (o ? o : ""); }

    String operator+(const String& o) const { return String(s + o.s); }
};

inline cJSON* cGet(cJSON* obj, const char* key) { return cJSON_GetObjectItem(obj, key); }
inline const char* cStr(cJSON* obj, const char* key, const char* def = "") {
    cJSON* i = cGet(obj, key);
    return (i && cJSON_IsString(i)) ? i->valuestring : def;
}
inline int cInt(cJSON* obj, const char* key, int def = 0) {
    cJSON* i = cGet(obj, key);
    return (i && cJSON_IsNumber(i)) ? i->valueint : def;
}
inline bool cBool(cJSON* obj, const char* key, bool def = false) {
    cJSON* i = cGet(obj, key);
    if (!i) return def;
    if (cJSON_IsBool(i)) return cJSON_IsTrue(i);
    return def;
}
inline void cSet(cJSON* obj, const char* key, const char* val) {
    cJSON_DeleteItemFromObject(obj, key);
    cJSON_AddStringToObject(obj, key, val);
}
inline void cSetInt(cJSON* obj, const char* key, int val) {
    cJSON_DeleteItemFromObject(obj, key);
    cJSON_AddNumberToObject(obj, key, val);
}
inline void cSetBool(cJSON* obj, const char* key, bool val) {
    cJSON_DeleteItemFromObject(obj, key);
    cJSON_AddBoolToObject(obj, key, val);
}
inline String cSerialize(cJSON* obj) {
    char* s = cJSON_PrintUnformatted(obj);
    String r = s ? String(s) : "{}";
    if (s) cJSON_free(s);
    return r;
}
inline cJSON* cParse(const String& s) { return cJSON_Parse(s.c_str()); }
