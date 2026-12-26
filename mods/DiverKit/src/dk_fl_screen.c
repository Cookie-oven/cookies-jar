/* Screen (original lines 3617-3713): the loadout screen's identity token, the Ready widget's redaction box and the
 * concealment scope. Read only. */
#include "dk_fl.h"

#include <math.h>
#include <string.h>

/* Keep a roll concealed across the landing-map/equipment tab switch, but never carry concealment into a later
 * deployment. No native state is modified. */
TM_EXPORT(DK_Screen_redaction_scope)
{
    tv context = ARG(0);
    tv bytes = dk_read(fl_global(context, FL_CURRENT_MANAGER), 8);
    tv manager = dk_pointer(bytes, 0);
    tv session_bytes = dk_read(fl_global(context, FL_CURRENT_SESSION), 8);
    tv session = dk_pointer(session_bytes, 0);
    if (tm_isnil(manager) || tm_isnil(session)) RET1(NIL);
    tv bucket = dk_read(fl_add(manager, 0x62a0), 24);
    if (tm_isnil(bucket) || !tm_numeq(dk_u32(bucket, 0), 1) || !tm_numeq(dk_u32(bucket, 16), 0xe5) || tm_isnil(dk_pointer(bucket, 8))) RET1(NIL);
    tv peer = dk_read(fl_add(session, 0xb398), 8);
    if (tm_isnil(peer) || fl_zero8(peer)) RET1(NIL);
    if (!tm_eq(dk_read(fl_add(manager, 0x62a0), 24), bucket) || !tm_eq(dk_read(fl_global(context, FL_CURRENT_SESSION), 8), session_bytes)) RET1(NIL);
    RET1(CAT(bytes, session_bytes, bucket, peer));
}

TM_EXPORT(DK_Screen_redaction_box)
{
    tv anchor = ARG(1), detail = ARG(2); /* context: its api is dk_read */
    if (!tm_truthy(anchor) || !tm_truthy(detail) || !tm_truthy(tm_gets(detail, "card"))) RET1(NIL);
    /* Read the existing Ready widget: never estimate a height that could cover it. */
    tv widget = dk_read(fl_add(tm_gets(detail, "card"), 0x28b0), 164);
    if (tm_isnil(widget) || ((uint32_t)tm_num(dk_u32(widget, 0)) & 0x10) == 0) RET1(NIL);
    double opacity = fl_f32(widget, 84), sx = fl_f32(widget, 100), sy = fl_f32(widget, 140);
    double x = fl_f32(widget, 148), y = fl_f32(widget, 156), w = fl_f32(widget, 36) * sx, h = fl_f32(widget, 40) * sy;
    double vs[7] = {opacity, sx, sy, x, y, w, h};
    for (int i = 0; i < 7; i++)
        if (vs[i] != vs[i] || vs[i] < 0 || vs[i] > 32768) RET1(NIL);
    if (opacity < 0.995 || opacity > 1.01 || sx < 0.3 || sx > 4 || fabs(sx - sy) > 0.01) RET1(NIL);
    double ax = tm_num(tm_gets(anchor, "x")), ay = tm_num(tm_gets(anchor, "y")), aw = tm_num(tm_gets(anchor, "w"));
    double scale = aw / 420;
    if (fabs(x - ax) > 8 * scale || fabs(w - aw) > 16 * scale || h < 10) RET1(NIL);
    double bottom = y + h + 2 * scale, top = ay - 2 * scale;
    if (top - bottom < 120 * scale || top - bottom > 600 * scale) RET1(NIL);
    RET1(T("x", N(ax), "y", N(bottom), "w", N(aw), "h", N(top - bottom)));
}

/* Cheap visibility/identity check; the complete reader still runs before saving. */
TM_EXPORT(DK_Screen_identity)
{
    tv context = ARG(0);
    tv manager_bytes = dk_read(fl_global(context, FL_CURRENT_MANAGER), 8);
    tv session_bytes = dk_read(fl_global(context, FL_CURRENT_SESSION), 8);
    tv manager = dk_pointer(manager_bytes, 0), session = dk_pointer(session_bytes, 0);
    if (tm_isnil(manager) || tm_isnil(session)) RET1(NIL);
    tv bucket = dk_read(fl_add(manager, 0x62a0), 24);
    if (tm_isnil(bucket) || !tm_numeq(dk_u32(bucket, 0), 1) || !tm_numeq(dk_u32(bucket, 16), 0xe5)) RET1(NIL);
    tv owner = dk_pointer(bucket, 8);
    if (tm_isnil(owner)) RET1(NIL);
    double o = tm_num(owner);
    /* set_view at 0x1470d00: 0 = landing map, 1 = stratagem loadout. */
    tv view_bytes = dk_read(N(o + 8), 4);
    if (tm_isnil(view_bytes) || !tm_numeq(dk_u32(view_bytes, 0), 1)) RET1(NIL);
    /* Equipment selectors retain their parent loadout view during animation. Do not create/destroy our GUI or
     * acquire input on that transitional card. */
    tv nul = SL("\0", 1);
    if (!tm_eq(dk_read(N(o + 0x273990), 1), nul) || !tm_eq(dk_read(N(o + 0x2808), 1), nul)) RET1(NIL);
    tv slot_bytes = dk_read(N(o + 0x27d0), 4);
    tv slotv = tm_truthy(slot_bytes) ? dk_u32(slot_bytes, 0) : slot_bytes;
    if (!tm_truthy(slotv) || tm_num(slotv) >= 4) RET1(NIL);
    double slot = tm_num(slotv);
    tv peer = dk_read(N(session.n + 0xb398), 8);
    if (tm_isnil(peer) || fl_zero8(peer) || !tm_eq(dk_read(N(o + slot * 0x9f0 + 0x9f8), 8), peer)) RET1(NIL);
    double card = 0;
    int have = 0;
    for (int i = 0; i <= 3; i++)
    {
        double candidate = o + 0x53a78 + i * 0x1ee18;
        tv payload = dk_read(N(candidate + 0x1edf0), 8);
        tv card_slot = dk_read(N(candidate + 0x1edfc), 4);
        if (tm_truthy(payload) && tm_numeq(dk_pointer(payload, 0), o + slot * 0x9f0 + 0x10) && tm_truthy(card_slot) &&
            tm_numeq(dk_u32(card_slot, 0), slot))
        {
            if (have) RET1(NIL);
            card = candidate, have = 1;
        }
    }
    if (!have) RET1(NIL);
    /* Equipment toggle is card+0x1b820 (0x189b2f9), attached above the loadout controls at 0x189b37f..0x189b3d1.
     * card+0x28b0 is Ready. */
    tv widget = dk_read(N(card + 0x1b820), 164);
    if (tm_isnil(widget) || ((uint32_t)tm_num(dk_u32(widget, 0)) & 0x10) == 0) RET1(NIL);
    double opacity = fl_f32(widget, 84), sx = fl_f32(widget, 100), sy = fl_f32(widget, 140);
    if (!(opacity >= 0.995 && opacity <= 1.01 && sx >= 0.3 && sx <= 4 && fabs(sx - sy) < 0.01)) RET1(NIL);
    double bx = fl_f32(widget, 148), by = fl_f32(widget, 156), bw = fl_f32(widget, 36) * sx, bh = fl_f32(widget, 40) * sy;
    double vs[5] = {bx, by, bw, bh, sx};
    for (int i = 0; i < 5; i++)
        if (vs[i] != vs[i] || vs[i] < 0 || vs[i] > 32768) RET1(NIL);
    if (bw < 100 || bh < 10) RET1(NIL);
    if (!tm_eq(dk_read(fl_global(context, FL_CURRENT_MANAGER), 8), manager_bytes) ||
        !tm_eq(dk_read(fl_global(context, FL_CURRENT_SESSION), 8), session_bytes) || !tm_eq(dk_read(N(o + 8), 4), view_bytes) ||
        !tm_eq(dk_read(N(o + 0x273990), 1), nul) || !tm_eq(dk_read(N(o + 0x2808), 1), nul) ||
        !tm_numeq(dk_pointer(dk_read(N(card + 0x1edf0), 8), 0), o + slot * 0x9f0 + 0x10) ||
        !tm_eq(dk_read(N(card + 0x1edfc), 4), slot_bytes) || !tm_eq(dk_read(fl_add(manager, 0x62a0), 24), bucket) ||
        !tm_eq(dk_read(N(o + 0x27d0), 4), slot_bytes) || !tm_eq(dk_read(N(session.n + 0xb398), 8), peer) ||
        !tm_eq(dk_read(N(o + slot * 0x9f0 + 0x9f8), 8), peer))
        RET1(NIL);
    /* Internal token only, never written to disk/logs. */
    tv box = T("x", N(bx), "y", N(by), "w", N(bw), "h", N(bh), "scale", N(sx));
    tv detail = T("owner", N(o), "card", N(card), "slot", N(slot), "payload", N(o + slot * 0x9f0 + 0x10), "session", session);
    RET3(CAT(manager_bytes, session_bytes, bucket, slot_bytes, peer), box, detail);
}
