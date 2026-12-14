/*
 * AVR PROGMEM compatibility shim for ARM Cortex-M3 (flat memory space)
 */
#ifndef PGMSPACE_H
#define PGMSPACE_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define PROGMEM
#define PGM_P       const char *
#define PGM_VOID_P  const void *
#define PSTR(s)     (s)

#define pgm_read_byte(addr)       (*(const uint8_t *)(addr))
#define pgm_read_word(addr)       (*(const uint16_t *)(addr))
#define pgm_read_dword(addr)      (*(const uint32_t *)(addr))
#define pgm_read_float(addr)      (*(const float *)(addr))
#define pgm_read_ptr(addr)        (*(const void * const *)(addr))

#define pgm_read_byte_near(addr)  pgm_read_byte(addr)
#define pgm_read_word_near(addr)  pgm_read_word(addr)
#define pgm_read_dword_near(addr) pgm_read_dword(addr)
#define pgm_read_float_near(addr) pgm_read_float(addr)
#define pgm_read_ptr_near(addr)   pgm_read_ptr(addr)

#define pgm_read_byte_far(addr)   pgm_read_byte(addr)
#define pgm_read_word_far(addr)   pgm_read_word(addr)
#define pgm_read_dword_far(addr)  pgm_read_dword(addr)
#define pgm_read_float_far(addr)  pgm_read_float(addr)
#define pgm_read_ptr_far(addr)    pgm_read_ptr(addr)

#define memcpy_P(dest, src, num)  memcpy((dest), (src), (num))
#define memcmp_P(s1, s2, n)       memcmp((s1), (s2), (n))
#define strcpy_P(dest, src)       strcpy((dest), (src))
#define strncpy_P(dest, src, n)   strncpy((dest), (src), (n))
#define strcat_P(dest, src)       strcat((dest), (src))
#define strncat_P(dest, src, n)   strncat((dest), (src), (n))
#define strcmp_P(s1, s2)          strcmp((s1), (s2))
#define strncmp_P(s1, s2, n)      strncmp((s1), (s2), (n))
#define strlen_P(s)               strlen(s)
#define strnlen_P(s, n)           strnlen((s), (n))
#define strstr_P(s1, s2)          strstr((s1), (s2))
#define strchr_P(s, c)            strchr((s), (c))
#define snprintf_P(s, n, f, ...)  snprintf((s), (n), (f), ##__VA_ARGS__)
#define sprintf_P(s, f, ...)      sprintf((s), (f), ##__VA_ARGS__)

#endif /* PGMSPACE_H */
