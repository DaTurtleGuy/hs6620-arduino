/*
 * Minimal C++ ABI & Newlib Syscalls for Bare-Metal HS6620C (No OS)
 */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <errno.h>

extern "C" {

extern char __HeapBase;
extern char __HeapLimit;
static char *g_heap_end = &__HeapBase;

void *_sbrk(ptrdiff_t incr) {
    char *prev = g_heap_end;
    if (g_heap_end + incr > &__HeapLimit) {
        errno = ENOMEM;
        return (void *)-1;
    }
    g_heap_end += incr;
    return (void *)prev;
}

void _exit(int status) {
    (void)status;
    while (1) {
        __asm__ volatile ("wfi");
    }
}

int _close(int fd) { (void)fd; return -1; }
int _fstat(int fd, struct stat *st) { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd) { (void)fd; return 1; }
int _lseek(int fd, int ptr, int dir) { (void)fd; (void)ptr; (void)dir; return 0; }
int _read(int fd, char *ptr, int len) { (void)fd; (void)ptr; (void)len; return 0; }
int _write(int fd, char *ptr, int len) { (void)fd; (void)ptr; return len; }
int _kill(int pid, int sig) { (void)pid; (void)sig; errno = EINVAL; return -1; }
int _getpid(void) { return 1; }

void __cxa_pure_virtual(void) {
    while (1) {
        __asm__ volatile ("wfi");
    }
}

void __cxa_deleted_virtual(void) {
    while (1) {
        __asm__ volatile ("wfi");
    }
}

int __cxa_atexit(void (*func)(void *), void *arg, void *dso_handle) {
    (void)func; (void)arg; (void)dso_handle;
    return 0;
}

void *__dso_handle = nullptr;

} // extern "C"

void *operator new(size_t size) {
    return malloc(size ? size : 1);
}

void *operator new[](size_t size) {
    return malloc(size ? size : 1);
}

void operator delete(void *ptr) noexcept {
    free(ptr);
}

void operator delete[](void *ptr) noexcept {
    free(ptr);
}

void operator delete(void *ptr, size_t) noexcept {
    free(ptr);
}

void operator delete[](void *ptr, size_t) noexcept {
    free(ptr);
}
