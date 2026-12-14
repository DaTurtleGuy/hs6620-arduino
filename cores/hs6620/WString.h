/*
 * Lean Arduino-compatible String & __FlashStringHelper for HS6620C
 */
#ifndef WSTRING_H
#define WSTRING_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

class __FlashStringHelper;
#define F(string_literal) (reinterpret_cast<const __FlashStringHelper *>(string_literal))

class String {
public:
    String(const char *cstr = "");
    String(const String &str);
    String(const __FlashStringHelper *pstr);
    explicit String(char c);
    explicit String(unsigned char value, unsigned char base = 10);
    explicit String(int value, unsigned char base = 10);
    explicit String(unsigned int value, unsigned char base = 10);
    explicit String(long value, unsigned char base = 10);
    explicit String(unsigned long value, unsigned char base = 10);
    explicit String(float value, unsigned char decimalPlaces = 2);
    explicit String(double value, unsigned char decimalPlaces = 2);
    ~String();

    unsigned char reserve(unsigned int size);
    inline unsigned int length(void) const { return _len; }
    inline const char *c_str(void) const { return _buf ? _buf : ""; }

    String &operator=(const String &rhs);
    String &operator=(const char *cstr);
    String &operator=(const __FlashStringHelper *pstr);

    unsigned char concat(const String &str);
    unsigned char concat(const char *cstr);
    unsigned char concat(char c);
    unsigned char concat(int num);
    unsigned char concat(unsigned int num);
    unsigned char concat(long num);
    unsigned char concat(unsigned long num);
    unsigned char concat(float num);
    unsigned char concat(double num);
    unsigned char concat(const __FlashStringHelper *str);

    String &operator+=(const String &rhs) { concat(rhs); return *this; }
    String &operator+=(const char *cstr)  { concat(cstr); return *this; }
    String &operator+=(char c)            { concat(c); return *this; }
    String &operator+=(int num)           { concat(num); return *this; }
    String &operator+=(unsigned int num)  { concat(num); return *this; }
    String &operator+=(long num)          { concat(num); return *this; }
    String &operator+=(unsigned long num) { concat(num); return *this; }
    String &operator+=(float num)         { concat(num); return *this; }
    String &operator+=(double num)        { concat(num); return *this; }

    friend String operator+(const String &lhs, const String &rhs) { String r(lhs); r.concat(rhs); return r; }
    friend String operator+(const String &lhs, const char *rhs)   { String r(lhs); r.concat(rhs); return r; }
    friend String operator+(const char *lhs, const String &rhs)   { String r(lhs); r.concat(rhs); return r; }

    bool equals(const String &s) const;
    bool equals(const char *cstr) const;
    bool equalsIgnoreCase(const String &s) const;
    bool operator==(const String &rhs) const { return equals(rhs); }
    bool operator==(const char *cstr) const  { return equals(cstr); }
    bool operator!=(const String &rhs) const { return !equals(rhs); }
    bool operator!=(const char *cstr) const  { return !equals(cstr); }
    bool operator<(const String &rhs) const  { return strcmp(c_str(), rhs.c_str()) < 0; }
    bool operator>(const String &rhs) const  { return strcmp(c_str(), rhs.c_str()) > 0; }
    bool operator<=(const String &rhs) const { return strcmp(c_str(), rhs.c_str()) <= 0; }
    bool operator>=(const String &rhs) const { return strcmp(c_str(), rhs.c_str()) >= 0; }

    char charAt(unsigned int index) const;
    void setCharAt(unsigned int index, char c);
    char operator[](unsigned int index) const { return charAt(index); }
    char &operator[](unsigned int index);

    int indexOf(char ch, unsigned int fromIndex = 0) const;
    int indexOf(const String &str, unsigned int fromIndex = 0) const;
    int lastIndexOf(char ch) const;
    bool startsWith(const String &prefix, unsigned int offset = 0) const;
    bool endsWith(const String &suffix) const;
    String substring(unsigned int beginIndex) const { return substring(beginIndex, _len); }
    String substring(unsigned int beginIndex, unsigned int endIndex) const;

    void replace(char find, char replace);
    void remove(unsigned int index, unsigned int count = (unsigned int)-1);
    void toLowerCase(void);
    void toUpperCase(void);
    void trim(void);

    long toInt(void) const;
    float toFloat(void) const;
    double toDouble(void) const;

    explicit operator bool() const { return _buf != nullptr && _len > 0; }

private:
    char *_buf;
    unsigned int _cap;
    unsigned int _len;

    void init(void);
    void invalidate(void);
    unsigned char changeBuffer(unsigned int maxStrLen);
    unsigned char concat(const char *cstr, unsigned int length);
    String &copy(const char *cstr, unsigned int length);
};

#endif /* WSTRING_H */
