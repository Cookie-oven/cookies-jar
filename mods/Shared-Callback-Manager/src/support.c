/* Freestanding C support. MIT. Copyright (c) 2026 enochlophobianumerophobia. */
#include <stddef.h>
void* memset(void* destination, int value, size_t length) {
    unsigned char* p = destination;
    for (size_t i = 0; i < length; ++i) p[i] = (unsigned char)value;
    return destination;
}
void* memcpy(void* destination, const void* source, size_t length) {
    unsigned char* d = destination;
    const unsigned char* s = source;
    for (size_t i = 0; i < length; ++i) d[i] = s[i];
    return destination;
}
