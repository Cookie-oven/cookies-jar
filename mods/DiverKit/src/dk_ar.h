/* Group ar (Armory, ArmoryApply, ArmoryTransmog, ArmoryUI, PrivateTransmog): helpers shared by its files. */
#ifndef DK_AR_H
#define DK_AR_H
#include "dk.h"

/* tostring(value):gsub('^.-:%d+: ','') (first result) */
tv dk_ar_reason(tv value);
/* 'armor:'..value:sub(3):lower() */
tv dk_ar_ident(tv value);
/* the original's CURRENT anchors used here (top-level CURRENT={manager=0x3326e68,session=0x347cef0,...}) */
#define DK_AR_CURRENT_MANAGER 0x3326e68
#define DK_AR_CURRENT_SESSION 0x347cef0
/* context.game + Compat.address(context, rva) */
double dk_ar_global(tv context, double rva);
/* Compat.verify(context) is truthy */
int dk_ar_compat_ok(tv context);

#define AR_MODEL(name, ...) DK_CALLT(dk_model_table(), (name), __VA_ARGS__)
#define AR_APPLY(name, ...) DK_CALLT(dk_apply_table(), (name), __VA_ARGS__)

#endif
