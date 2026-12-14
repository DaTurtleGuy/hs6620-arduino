/*
 * Arduino-compatible Stream class for HS6620C
 */
#ifndef STREAM_H
#define STREAM_H

#include "Print.h"

class Stream : public Print {
protected:
    unsigned long _timeout;
    unsigned long _startMillis;
    int timedRead();
    int timedPeek();
    int peekNextDigit(bool detectDecimal);

public:
    Stream() : _timeout(1000), _startMillis(0) {}
    virtual ~Stream() {}

    virtual int available() = 0;
    virtual int read() = 0;
    virtual int peek() = 0;

    void setTimeout(unsigned long timeout) { _timeout = timeout; }
    unsigned long getTimeout(void) const { return _timeout; }

    bool find(const char *target);
    bool find(const char *target, size_t length);
    bool findUntil(const char *target, const char *terminator);
    bool findUntil(const char *target, size_t targetLen, const char *terminator, size_t termLen);

    long parseInt();
    float parseFloat();

    size_t readBytes(char *buffer, size_t length);
    size_t readBytes(uint8_t *buffer, size_t length) { return readBytes((char *)buffer, length); }
    size_t readBytesUntil(char terminator, char *buffer, size_t length);
    size_t readBytesUntil(char terminator, uint8_t *buffer, size_t length) {
        return readBytesUntil(terminator, (char *)buffer, length);
    }

    String readString();
    String readStringUntil(char terminator);
};

#endif /* STREAM_H */
