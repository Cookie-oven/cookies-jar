/* Hooks the host (the HellForge entry point, or an offline test) installs. Any NULL hook uses the real Windows call. */
#ifndef TM_HOST_H
#define TM_HOST_H
#include <stddef.h>
#include <stdint.h>

typedef struct tm_host_hooks
{
    void (*log)(const char* line);
    double (*now_ms)(void);
    int (*read)(uint64_t at, void* out, size_t n);
    int (*write)(uint64_t at, const void* data, size_t n);
    int (*writable)(uint64_t at, size_t n);
    int (*executable)(uint64_t at);
    uint64_t (*module_base)(const char* name, size_t* size);
    double (*clock)(void); /* os.clock() in tests */
} tm_host_hooks;

extern tm_host_hooks tm_host;

#endif
