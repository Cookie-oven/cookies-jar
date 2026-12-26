/* The pv group's extra declarations: SkinPreviews and its nested modules (Probe, Native, PreviewBindingProof,
 * PreviewBinding, Thumbnails). */
#ifndef DK_PV_H
#define DK_PV_H
#include "dk.h"

/* kernel.VirtualQuery(at, buffer, 48): the 48-byte MEMORY_BASIC_INFORMATION as a string, or nil when the call does
 * not return 48. Offline tests set dk_pv_query_hook (fill out[48], return the byte count). */
tv dk_pv_virtual_query(double at);
extern int (*dk_pv_query_hook)(double at, unsigned char out[48]);


/* a native function value (Native's self.fn result): calling it calls the address with the integer arguments */
tv dk_pv_native_fn(double at, const char* decl);

/* Thumbnails' constants (its M table): enabled, resource, poll_interval, watch_interval, timeout, skin_capacity */
tv dk_pv_thumbnails_table(void);
#endif
