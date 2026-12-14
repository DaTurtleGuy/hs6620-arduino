/*
 * Arduino-compatible Stream implementation for HS6620C
 */
#include "Arduino.h"
#include "Stream.h"

int Stream::timedRead() {
    _startMillis = millis();
    do {
        int c = read();
        if (c >= 0) return c;
    } while (millis() - _startMillis < _timeout);
    return -1;
}

int Stream::timedPeek() {
    _startMillis = millis();
    do {
        int c = peek();
        if (c >= 0) return c;
    } while (millis() - _startMillis < _timeout);
    return -1;
}

int Stream::peekNextDigit(bool detectDecimal) {
    int c;
    while (1) {
        c = timedPeek();
        if (c < 0 || c == '-' || (c >= '0' && c <= '9') || (detectDecimal && c == '.')) {
            return c;
        }
        read();
    }
}

bool Stream::find(const char *target) {
    return findUntil(target, strlen(target), nullptr, 0);
}

bool Stream::find(const char *target, size_t length) {
    return findUntil(target, length, nullptr, 0);
}

bool Stream::findUntil(const char *target, const char *terminator) {
    return findUntil(target, target ? strlen(target) : 0, terminator, terminator ? strlen(terminator) : 0);
}

bool Stream::findUntil(const char *target, size_t targetLen, const char *terminator, size_t termLen) {
    if (!target || targetLen == 0) return true;
    size_t t_idx = 0;
    size_t term_idx = 0;
    int c;
    while ((c = timedRead()) >= 0) {
        if ((char)c == target[t_idx]) {
            if (++t_idx >= targetLen) return true;
        } else {
            t_idx = ((char)c == target[0]) ? 1 : 0;
        }
        if (terminator && termLen > 0) {
            if ((char)c == terminator[term_idx]) {
                if (++term_idx >= termLen) return false;
            } else {
                term_idx = ((char)c == terminator[0]) ? 1 : 0;
            }
        }
    }
    return false;
}

long Stream::parseInt() {
    bool isNegative = false;
    long value = 0;
    int c = peekNextDigit(false);
    if (c < 0) return 0;

    do {
        if (c == '-') {
            isNegative = true;
        } else if (c >= '0' && c <= '9') {
            value = value * 10 + (c - '0');
        }
        read();
        c = timedPeek();
    } while (c >= '0' && c <= '9');

    return isNegative ? -value : value;
}

float Stream::parseFloat() {
    bool isNegative = false;
    bool isFraction = false;
    long value = 0;
    float fraction = 1.0f;

    int c = peekNextDigit(true);
    if (c < 0) return 0.0f;

    do {
        if (c == '-') {
            isNegative = true;
        } else if (c == '.') {
            isFraction = true;
        } else if (c >= '0' && c <= '9') {
            value = value * 10 + (c - '0');
            if (isFraction) fraction *= 0.1f;
        }
        read();
        c = timedPeek();
    } while ((c >= '0' && c <= '9') || (c == '.' && !isFraction));

    float res = (float)value * fraction;
    return isNegative ? -res : res;
}

size_t Stream::readBytes(char *buffer, size_t length) {
    size_t count = 0;
    while (count < length) {
        int c = timedRead();
        if (c < 0) break;
        *buffer++ = (char)c;
        count++;
    }
    return count;
}

size_t Stream::readBytesUntil(char terminator, char *buffer, size_t length) {
    size_t count = 0;
    while (count < length) {
        int c = timedRead();
        if (c < 0 || c == terminator) break;
        *buffer++ = (char)c;
        count++;
    }
    return count;
}

String Stream::readString() {
    String ret;
    int c = timedRead();
    while (c >= 0) {
        ret += (char)c;
        c = timedRead();
    }
    return ret;
}

String Stream::readStringUntil(char terminator) {
    String ret;
    int c = timedRead();
    while (c >= 0 && c != terminator) {
        ret += (char)c;
        c = timedRead();
    }
    return ret;
}
