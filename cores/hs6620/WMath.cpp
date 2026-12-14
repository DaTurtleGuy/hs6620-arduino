/*
 * Arduino WMath functions
 */
#include "Arduino.h"

static uint32_t g_rand_state = 0x12345678u;

void randomSeed(unsigned long seed) {
    if (seed != 0) {
        g_rand_state = (uint32_t)seed;
    }
}

static uint32_t xorshift32(void) {
    uint32_t x = g_rand_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rand_state = x;
    return x;
}

long random(long howbig) {
    if (howbig <= 0) return 0;
    return (long)(xorshift32() % (uint32_t)howbig);
}

long random(long howsmall, long howbig) {
    if (howsmall >= howbig) return howsmall;
    long diff = howbig - howsmall;
    return random(diff) + howsmall;
}

long map(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

uint16_t makeWord(uint16_t w) {
    return w;
}

uint16_t makeWord(uint8_t h, uint8_t l) {
    return (uint16_t)((h << 8) | l);
}
