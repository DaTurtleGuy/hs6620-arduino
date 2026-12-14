/*
 * Minimal dtostrf() implementation (avoids pulling in heavy printf float)
 */
#include "avr/dtostrf.h"
#include <stdint.h>
#include <math.h>
#include <string.h>

char *dtostrf(double val, signed char width, unsigned char prec, char *sout) {
    char buf[40];
    int idx = 0;

    if (isnan(val)) {
        strcpy(sout, "nan");
        return sout;
    }
    if (isinf(val)) {
        strcpy(sout, val < 0 ? "-inf" : "inf");
        return sout;
    }

    int neg = 0;
    if (val < 0.0) {
        neg = 1;
        val = -val;
    }

    /* Round to requested precision */
    double rounding = 0.5;
    for (unsigned char i = 0; i < prec; i++) {
        rounding *= 0.1;
    }
    val += rounding;

    uint32_t int_part = (uint32_t)val;
    double frac_part = val - (double)int_part;

    /* Integer part (reversed) */
    char tmp[16];
    int tlen = 0;
    if (int_part == 0) {
        tmp[tlen++] = '0';
    } else {
        while (int_part > 0 && tlen < (int)sizeof(tmp)) {
            tmp[tlen++] = (char)('0' + (int_part % 10));
            int_part /= 10;
        }
    }

    if (neg) buf[idx++] = '-';
    while (tlen > 0) buf[idx++] = tmp[--tlen];

    if (prec > 0) {
        buf[idx++] = '.';
        for (unsigned char i = 0; i < prec && idx < (int)sizeof(buf) - 1; i++) {
            frac_part *= 10.0;
            int digit = (int)frac_part;
            if (digit > 9) digit = 9;
            buf[idx++] = (char)('0' + digit);
            frac_part -= (double)digit;
        }
    }
    buf[idx] = '\0';

    int min_width = (width < 0) ? -width : width;
    int pad = min_width - idx;
    char *out = sout;

    if (width >= 0 && pad > 0) {
        while (pad--) *out++ = ' ';
    }
    memcpy(out, buf, (size_t)idx);
    out += idx;
    if (width < 0 && pad > 0) {
        while (pad--) *out++ = ' ';
    }
    *out = '\0';
    return sout;
}
