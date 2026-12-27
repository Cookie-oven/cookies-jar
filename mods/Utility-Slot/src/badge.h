/* The utility tile, from USS 0.8.3-cookie.12's badge (our work): a small tile right of the HUD's weapon panel with a
 * key tag (the bound key, "6" by default) and the carried utility's icon. Drawn on the render thread from badge_kind (game thread writes it). */
#ifndef US_BADGE_H
#define US_BADGE_H
#include "badge_icons.h"
#include "badge_minisilo.h"

enum { BADGE_NONE = 0, BADGE_SILO = 1, BADGE_C4 = 2, BADGE_MINISILO = 3 };
static HfImage* badge_images[4];
/* 0.3.0: the Mini-Silo Pack's pointer (cookie/mini-silo/pointer, a Silo remote copy): its own tile, and none of the Silo remote's
 * handling (guard, aim, spent remote): it is never used up, it fires its pack's missiles. Found by name at ENTITIES_READY. */
static unsigned char minisilo_id[8];
static int have_minisilo;
static unsigned badge_images_tried;
static unsigned char badge_rgba[USS_BADGE_ICON_SIZE * USS_BADGE_ICON_SIZE * 4];
/* 0.2.6: the user (11-30): the tile is missing. The render thread counts what it does, the game thread logs it
 * ("badge:" lines) and reopens the screen if the host ever closed it (a closed screen is never drawn again). */
static atomic_uint badge_calls, badge_tiles, badge_closed, badge_small, badge_width;
static int badge_id;

static unsigned badge_kind_of(const unsigned char identity[8])
{
    static const unsigned char c4[8] = {0x3d, 0x2f, 0xf5, 0x21, 0x63, 0x0d, 0xf5, 0x51};
    if (!memcmp(identity, c4, 8)) return BADGE_C4;
    return have_minisilo && !memcmp(identity, minisilo_id, 8) ? BADGE_MINISILO : BADGE_SILO;
}

static HfImage* badge_image(const HfDraw* d, const unsigned char* mask)
{
    unsigned i, n = USS_BADGE_ICON_SIZE * USS_BADGE_ICON_SIZE;
    for (i = 0; i < n; ++i) {
        badge_rgba[i * 4 + 0] = 188; /* the HUD's icon cream */
        badge_rgba[i * 4 + 1] = 187;
        badge_rgba[i * 4 + 2] = 164;
        badge_rgba[i * 4 + 3] = mask[i];
    }
    return d->image_create(USS_BADGE_ICON_SIZE, USS_BADGE_ICON_SIZE, badge_rgba);
}

/* The tag's text: letters and digits as they are, F1-F12, N0-N9 (numpad), M3-M5 (mouse), a few others, else "?". */
static void badge_key_name(unsigned vk, char out[8])
{
    out[0] = '?'; out[1] = 0;
    if (vk == US_PAD) { strcpy(out, "PAD"); return; } /* 0.3.4: a controller button; which one, the menu does not tell us */
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) { out[0] = (char)vk; return; }
    if (vk >= VK_F1 && vk <= VK_F12) { snprintf(out, 8, "F%u", vk - VK_F1 + 1); return; }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { snprintf(out, 8, "N%u", vk - VK_NUMPAD0); return; }
    switch (vk) {
    case VK_MBUTTON: strcpy(out, "M3"); break;
    case VK_XBUTTON1: strcpy(out, "M4"); break;
    case VK_XBUTTON2: strcpy(out, "M5"); break;
    case VK_TAB: strcpy(out, "TB"); break;
    case VK_CAPITAL: strcpy(out, "CL"); break;
    case VK_SPACE: strcpy(out, "SP"); break;
    case VK_OEM_3: strcpy(out, "`"); break;
    default: break;
    }
}

static void badge_opened(void* user, int open)
{
    (void)user;
    if (!open) atomic_store(&badge_closed, 1);
}
static int badge_draw(void* user, const HfDraw* d, const HfInput* input, float dt)
{
    const float x = 416.0f, y = 977.0f;
    char label[8];
    unsigned kind;
    float tag;
    (void)user; (void)dt;
    atomic_fetch_add(&badge_calls, 1);
    if (input && input->closing) { atomic_store(&badge_closed, 1); return 0; }
    if (!d || d->size < offsetof(HfDraw, image) + sizeof d->image) { atomic_store(&badge_small, 1); return 1; }
    atomic_store(&badge_width, (unsigned)d->width);
    if (!badge_images_tried) {
        badge_images_tried = 1;
        badge_images[BADGE_SILO] = badge_image(d, uss_badge_silo);
        badge_images[BADGE_C4] = badge_image(d, uss_badge_c4);
        badge_images[BADGE_MINISILO] = badge_image(d, uss_badge_minisilo_remote);
    }
    kind = atomic_load(&badge_kind);
    if (kind != BADGE_SILO && kind != BADGE_C4 && kind != BADGE_MINISILO) return 1;
    atomic_fetch_add(&badge_tiles, 1);
    {
        /* USS cookie.12: the HUD panel's own grey (34,37,32) at 51 %, a near-white 1-unit edge. */
        const float x0 = x + 6.0f, y0 = y + 3.0f, x1 = x + 82.0f, y1 = y + 45.0f;
        const HfColour fill = HF_RGBA(34, 37, 32, 130), edge = HF_RGBA(200, 205, 195, 12);
        d->rect(x0, y0, x1, y1, fill, 0, 0.0f);
        d->rect(x0, y0, x1, y0 + 1.0f, edge, 0, 0.0f);
        d->rect(x0, y1 - 1.0f, x1, y1, edge, 0, 0.0f);
        d->rect(x0, y0 + 1.0f, x0 + 1.0f, y1 - 1.0f, edge, 0, 0.0f);
        d->rect(x1 - 1.0f, y0 + 1.0f, x1, y1 - 1.0f, edge, 0, 0.0f);
    }
    badge_key_name(atomic_load(&badge_vk), label);
    tag = label[1] && label[2] ? 14.0f : label[1] ? 11.0f : 9.0f; /* PAD: 28 wide; half width: 18 for one character, 22 for two (0.2.0: the bound key) */
    d->rect(x + 23.0f - tag, y + 14.0f, x + 23.0f + tag, y + 34.0f, HF_RGBA(238, 238, 238, 255), 0, 0.0f);
    d->text(x + 23.0f, y + 24.0f, label, label[1] ? 12.0f : 15.0f, HF_FACE_TITLE, HF_ALIGN_CENTRE, HF_RGBA(51, 51, 51, 255)); /* #333333 */
    if (badge_images[kind]) {
        HfRect box = {x + 38.0f, y + 5.0f, x + 76.0f, y + 43.0f};
        d->image(badge_images[kind], &box, NULL, HF_RGBA(255, 255, 255, 255));
    }
    return 1;
}

static void badge_register(void)
{
    static HfScreen screen;
    int id;
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || !hf->add_screen || !hf->screen_show) {
        hf->log(me, "no overlay screens (SDK 17); no badge");
        return;
    }
    screen.size = sizeof screen;
    screen.name = "Utility Slot badge";
    screen.draw = badge_draw;
    screen.opened = badge_opened;
    id = hf->add_screen(me, &screen);
    if (id <= 0) { hf->log(me, "badge screen refused; no badge"); return; }
    badge_id = id;
    hf->screen_show(me, id, 1);
}

/* Game thread, every tick: say what the tile does, once per change; reopen a closed screen. */
static void badge_watch(uint64_t now)
{
    static uint64_t next, want_since;
    static unsigned last_calls, last_tiles, said_first, said_missing, said_small;
    unsigned kind = atomic_load(&badge_kind), calls, tiles;
    if (atomic_exchange(&badge_closed, 0) && badge_id > 0) {
        hf->log(me, "badge: the overlay closed the tile's screen; opened again");
        hf->screen_show(me, badge_id, 1);
    }
    if (atomic_load(&badge_small) && !said_small++) hf->log(me, "badge: the overlay's draw table is older than the tile needs: nothing drawn");
    if (!kind) { want_since = 0; return; }
    if (!want_since) want_since = now;
    if (now < next) return;
    next = now + 2000;
    calls = atomic_load(&badge_calls); tiles = atomic_load(&badge_tiles);
    if (tiles != last_tiles) {
        if (!said_first++ || said_missing)
            hf->log(me, "badge: drawing the %s tile (screen %.0f units wide; %u draw calls so far)", kind == BADGE_C4 ? "C4" : kind == BADGE_MINISILO ? "Mini-Silo pointer" : "Silo",
                (double)atomic_load(&badge_width), calls);
        said_missing = 0;
    } else if (now - want_since >= 2000 && !said_missing++) {
        hf->log(me, "badge: a utility is carried but the tile was not drawn for 2 s: the overlay %s (draw calls %u, before %u); reopening its screen",
            calls != last_calls ? "calls the screen, yet it drew nothing" : "never calls the screen", calls, last_calls);
        if (badge_id > 0) hf->screen_show(me, badge_id, 1);
    }
    last_calls = calls; last_tiles = tiles;
}
#endif
