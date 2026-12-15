/*
 * Lean Arduino-compatible String implementation for HS6620C
 */
#include "WString.h"
#include "avr/dtostrf.h"
#include <stdio.h>

static void ultoa_base(unsigned long val, char *buf, unsigned char base) {
    if (base < 2 || base > 36) base = 10;
    char tmp[36];
    int i = 0;
    if (val == 0) {
        buf[0] = '0';
        buf[1] = '\0';
        return;
    }
    while (val > 0) {
        unsigned long d = val % base;
        tmp[i++] = (char)(d < 10 ? ('0' + d) : ('a' + d - 10));
        val /= base;
    }
    int j = 0;
    while (i > 0) buf[j++] = tmp[--i];
    buf[j] = '\0';
}

static void ltoa_base(long val, char *buf, unsigned char base) {
    if (base == 10 && val < 0) {
        *buf++ = '-';
        ultoa_base((unsigned long)(-val), buf, base);
    } else {
        ultoa_base((unsigned long)val, buf, base);
    }
}

void String::init(void) {
    _buf = nullptr;
    _cap = 0;
    _len = 0;
}

void String::invalidate(void) {
    if (_buf) free(_buf);
    _buf = nullptr;
    _cap = 0;
    _len = 0;
}

unsigned char String::changeBuffer(unsigned int maxStrLen) {
    char *newbuf = (char *)realloc(_buf, maxStrLen + 1);
    if (newbuf) {
        _buf = newbuf;
        _cap = maxStrLen;
        return 1;
    }
    return 0;
}

unsigned char String::reserve(unsigned int size) {
    if (_buf && _cap >= size) return 1;
    if (changeBuffer(size)) {
        if (_len == 0) _buf[0] = '\0';
        return 1;
    }
    return 0;
}

String &String::copy(const char *cstr, unsigned int length) {
    if (!reserve(length)) {
        invalidate();
        return *this;
    }
    _len = length;
    if (cstr && length) memcpy(_buf, cstr, length);
    _buf[_len] = '\0';
    return *this;
}

String::String(const char *cstr) {
    init();
    if (cstr) copy(cstr, (unsigned int)strlen(cstr));
}

String::String(const String &str) {
    init();
    if (str._buf) copy(str._buf, str._len);
}

String::String(const __FlashStringHelper *pstr) {
    init();
    const char *s = reinterpret_cast<const char *>(pstr);
    if (s) copy(s, (unsigned int)strlen(s));
}

String::String(char c) {
    init();
    char buf[2] = { c, '\0' };
    copy(buf, 1);
}

String::String(unsigned char value, unsigned char base) {
    init();
    char buf[12];
    ultoa_base(value, buf, base);
    copy(buf, (unsigned int)strlen(buf));
}

String::String(int value, unsigned char base) {
    init();
    char buf[36];
    ltoa_base(value, buf, base);
    copy(buf, (unsigned int)strlen(buf));
}

String::String(unsigned int value, unsigned char base) {
    init();
    char buf[36];
    ultoa_base(value, buf, base);
    copy(buf, (unsigned int)strlen(buf));
}

String::String(long value, unsigned char base) {
    init();
    char buf[36];
    ltoa_base(value, buf, base);
    copy(buf, (unsigned int)strlen(buf));
}

String::String(unsigned long value, unsigned char base) {
    init();
    char buf[36];
    ultoa_base(value, buf, base);
    copy(buf, (unsigned int)strlen(buf));
}

String::String(float value, unsigned char decimalPlaces) {
    init();
    char buf[40];
    dtostrf((double)value, 0, decimalPlaces, buf);
    copy(buf, (unsigned int)strlen(buf));
}

String::String(double value, unsigned char decimalPlaces) {
    init();
    char buf[40];
    dtostrf(value, 0, decimalPlaces, buf);
    copy(buf, (unsigned int)strlen(buf));
}

String::~String() {
    invalidate();
}

String &String::operator=(const String &rhs) {
    if (this == &rhs) return *this;
    if (rhs._buf) copy(rhs._buf, rhs._len);
    else invalidate();
    return *this;
}

String &String::operator=(const char *cstr) {
    if (cstr) copy(cstr, (unsigned int)strlen(cstr));
    else invalidate();
    return *this;
}

String &String::operator=(const __FlashStringHelper *pstr) {
    const char *s = reinterpret_cast<const char *>(pstr);
    if (s) copy(s, (unsigned int)strlen(s));
    else invalidate();
    return *this;
}

unsigned char String::concat(const char *cstr, unsigned int length) {
    if (!cstr) return 0;
    if (length == 0) return 1;
    unsigned int newlen = _len + length;
    if (!reserve(newlen)) return 0;
    memcpy(_buf + _len, cstr, length);
    _len = newlen;
    _buf[_len] = '\0';
    return 1;
}

unsigned char String::concat(const String &str) { return concat(str._buf, str._len); }
unsigned char String::concat(const char *cstr)  { return cstr ? concat(cstr, (unsigned int)strlen(cstr)) : 0; }
unsigned char String::concat(char c)            { char b[2] = {c, 0}; return concat(b, 1); }
unsigned char String::concat(int num)           { char b[16]; ltoa_base(num, b, 10); return concat(b, (unsigned int)strlen(b)); }
unsigned char String::concat(unsigned int num)  { char b[16]; ultoa_base(num, b, 10); return concat(b, (unsigned int)strlen(b)); }
unsigned char String::concat(long num)          { char b[16]; ltoa_base(num, b, 10); return concat(b, (unsigned int)strlen(b)); }
unsigned char String::concat(unsigned long num) { char b[16]; ultoa_base(num, b, 10); return concat(b, (unsigned int)strlen(b)); }
unsigned char String::concat(float num)         { char b[40]; dtostrf(num, 0, 2, b); return concat(b, (unsigned int)strlen(b)); }
unsigned char String::concat(double num)        { char b[40]; dtostrf(num, 0, 2, b); return concat(b, (unsigned int)strlen(b)); }
unsigned char String::concat(const __FlashStringHelper *str) { return concat(reinterpret_cast<const char *>(str)); }

bool String::equals(const String &s) const {
    if (_len != s._len) return false;
    if (_len == 0) return true;
    return memcmp(_buf, s._buf, _len) == 0;
}

bool String::equals(const char *cstr) const {
    if (!cstr) return _len == 0;
    return strcmp(c_str(), cstr) == 0;
}

bool String::equalsIgnoreCase(const String &s) const {
    if (_len != s._len) return false;
    for (unsigned int i = 0; i < _len; i++) {
        if (tolower((unsigned char)_buf[i]) != tolower((unsigned char)s._buf[i])) return false;
    }
    return true;
}

char String::charAt(unsigned int index) const {
    if (index >= _len || !_buf) return 0;
    return _buf[index];
}

void String::setCharAt(unsigned int index, char c) {
    if (index < _len && _buf) _buf[index] = c;
}

char &String::operator[](unsigned int index) {
    /* NOTE (Arduino core convention): out-of-range index returns a shared
     * static dummy, NOT a reference into the buffer. Writing through it
     * (e.g. s[5] = 'x' on a short string) silently does nothing — it does
     * not corrupt memory, but it also does not grow the string. Use
     * setCharAt() + bounds checks if you need strict behaviour. */
    static char dummy = 0;
    if (index >= _len || !_buf) {
        dummy = 0;
        return dummy;
    }
    return _buf[index];
}

int String::indexOf(char ch, unsigned int fromIndex) const {
    if (fromIndex >= _len || !_buf) return -1;
    const char *p = strchr(_buf + fromIndex, ch);
    return p ? (int)(p - _buf) : -1;
}

int String::indexOf(const String &str, unsigned int fromIndex) const {
    if (fromIndex >= _len || !_buf || !str._buf) return -1;
    const char *p = strstr(_buf + fromIndex, str._buf);
    return p ? (int)(p - _buf) : -1;
}

int String::lastIndexOf(char ch) const {
    if (!_buf || _len == 0) return -1;
    const char *p = strrchr(_buf, ch);
    return p ? (int)(p - _buf) : -1;
}

bool String::startsWith(const String &prefix, unsigned int offset) const {
    if (offset + prefix._len > _len) return false;
    if (prefix._len == 0) return true;
    return memcmp(_buf + offset, prefix._buf, prefix._len) == 0;
}

bool String::endsWith(const String &suffix) const {
    if (suffix._len > _len) return false;
    if (suffix._len == 0) return true;
    return memcmp(_buf + (_len - suffix._len), suffix._buf, suffix._len) == 0;
}

String String::substring(unsigned int beginIndex, unsigned int endIndex) const {
    String out;
    if (beginIndex > endIndex) {
        unsigned int t = beginIndex;
        beginIndex = endIndex;
        endIndex = t;
    }
    if (beginIndex >= _len || !_buf) return out;
    if (endIndex > _len) endIndex = _len;
    out.copy(_buf + beginIndex, endIndex - beginIndex);
    return out;
}

void String::replace(char find, char rep) {
    if (!_buf) return;
    for (unsigned int i = 0; i < _len; i++) {
        if (_buf[i] == find) _buf[i] = rep;
    }
}

void String::remove(unsigned int index, unsigned int count) {
    if (!_buf || index >= _len) return;
    if (count > _len - index) count = _len - index;
    memmove(_buf + index, _buf + index + count, _len - index - count + 1);
    _len -= count;
}

void String::toLowerCase(void) {
    if (!_buf) return;
    for (unsigned int i = 0; i < _len; i++) _buf[i] = (char)tolower((unsigned char)_buf[i]);
}

void String::toUpperCase(void) {
    if (!_buf) return;
    for (unsigned int i = 0; i < _len; i++) _buf[i] = (char)toupper((unsigned char)_buf[i]);
}

void String::trim(void) {
    if (!_buf || _len == 0) return;
    char *begin = _buf;
    while (*begin && isspace((unsigned char)*begin)) begin++;
    char *end = _buf + _len - 1;
    while (end >= begin && isspace((unsigned char)*end)) end--;
    unsigned int newlen = (end >= begin) ? (unsigned int)(end - begin + 1) : 0;
    if (begin != _buf && newlen > 0) memmove(_buf, begin, newlen);
    _len = newlen;
    _buf[_len] = '\0';
}

long String::toInt(void) const {
    return _buf ? atol(_buf) : 0;
}

float String::toFloat(void) const {
    return _buf ? (float)atof(_buf) : 0.0f;
}

double String::toDouble(void) const {
    return _buf ? atof(_buf) : 0.0;
}
