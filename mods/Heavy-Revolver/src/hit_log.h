/* hit_log.h: what the gun's rounds really do (user 12-23: "damage seems off as well"). Reads only, changes nothing.
 * For each hit while our gun is held: the damage the game applies (before the target's armour), where it hit, and whether
 * our damage and bullet rows still hold config.h's numbers; then the damage and kills the mission's own statistics add
 * (after armour). At most HL_LINES lines a session. */
#define HL_LINES 160
static int hlHeld, hlLines; static ULONGLONG hlAt; static int hlBad = -1;

static void HlHeld(const HfWeaponEvent* e, uint64_t gun) { hlHeld = gun != 0 && e->resource == gun; }
static int HlRowsOff(const HfApi* hf, uint32_t damage, uint32_t bullet)
{
    const HfDamageInfo* d = (const HfDamageInfo*)hf->damage_row(damage); const HfProjectileSettings* p = (const HfProjectileSettings*)hf->projectile_row(bullet);
    if (d == NULL || p == NULL) return 1;
    return d->standard_damage != RV_DAMAGE || d->durable_damage != RV_DURABLE || d->armor_penetration[0] != RV_AP || p->damage != damage || p->velocity != RV_VELOCITY || p->mass != RV_MASS;
}
static void HlDamage(HfMod* mod, const HfDamageEvent* e, void* user)
{
    const HfApi* hf = HF_API(mod); (void)user;
    if (!hlHeld || e->kind > 1 || hlLines >= HL_LINES) return;
    int off = HlRowsOff(hf, g_damage, g_bullet); hlLines++; hlAt = GetTickCount64();
    if (off != hlBad) { hlBad = off; const HfDamageInfo* d = (const HfDamageInfo*)hf->damage_row(g_damage); hf->log(mod, "hits: our rows are %s at a hit (damage %d / %d, AP %u)", off ? "NOT OURS ANY MORE" : "as written", d ? d->standard_damage : -1, d ? d->durable_damage : -1, d ? d->armor_penetration[0] : 0); }
    hf->log(mod, "hit: target %u, %s, %d of %d damage before its armour, at %.1f %.1f %.1f", e->target & 0x3FFFFFu, e->kind ? "after a bounce" : "straight", e->amount, RV_DAMAGE, (double)e->position[0], (double)e->position[1], (double)e->position[2]);
}
static void HlStat(HfMod* mod, const HfStatEvent* e, void* user)
{
    (void)user; if (!hlHeld || hlLines >= HL_LINES || (e->stat != HF_STAT_DAMAGE && e->stat != HF_STAT_KILLS)) return;
    if (GetTickCount64() - hlAt > 1500) return;                                       /* not from a round of ours */
    hlLines++; HF_API(mod)->log(mod, "  counted: %s +%d (now %d)", e->stat == HF_STAT_KILLS ? "kills" : "damage after armour", e->added, e->total);
}
