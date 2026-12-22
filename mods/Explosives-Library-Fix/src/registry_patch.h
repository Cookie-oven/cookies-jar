/* 0.3.0-cookie.8: the registry lives in HellForge's own explosion table.
 *
 * Up to cookie.7 this file moved the game's table of 423 explosion rows (game.dll+0x37CC920) into a block of its own
 * with 64 more slots and rewrote every instruction that reads it. HellForge has had the same thing built in since
 * SDK 17 (add_explosion), and it moves the table itself as soon as any mod adds an explosion that way (TOX-14 and
 * Optical Arms do). Two owners of one table cannot work: the library then found a table of 427 rows where it expected
 * 423 and switched itself off ("EL DISABLED: unsupported existing explosion table"), and every consumer with it.
 *
 * Now the 64 slots are 64 explosion types the library asks HellForge for in its init (placeholders: copies of vanilla
 * explosion 1 that no projectile names). A registration writes the donor's row, with the consumer's damage and radii,
 * into its slot's row (explosion_row). The ABI and the slot of every name are unchanged; the ids are no longer
 * 423 + slot but first + slot, where first is the type HellForge gave slot 0 (consumers get the id from
 * register_explosion, none holds a fixed one). No code of the game is patched any more.
 * The cookie.7 source is kept in D:\HD2 Modding\_reference\explosives-library-0.3.0-cookie.7. */
#define NX_STATIC_TABLE 0x37CC920u /* the game's own table: still holds the vanilla rows' pointers after HellForge moved it */
#define NX_NATIVE 423u
#define NX_PLACEHOLDER 1u
static uint32_t nxFirst; /* the explosion type of slot 0 */
#define NX_PRIVATE nxFirst
static int nxReserved,nxReady;
static char nxSlotNames[64][40];

static const char* nxFailure="not attempted";
static uintptr_t nxFailureRva;

static int NxFail(const char* reason,uintptr_t rva)
{ nxFailure=reason;nxFailureRva=rva;return 0; }

/* hellforge_mod_init only (add_explosion's rule). */
static int NxReserve(const HfApi* hf,HfMod* mod)
{
    if (hf->version<17 || hf->size<offsetof(HfApi,explosion_row)+sizeof(void*))
        return NxFail("this HellForge has no explosion registry (SDK 17)",0);
    for (unsigned i=0;i<64;i++)
    {
        static const char digits[]="0123456789";
        strcpy(nxSlotNames[i],"hade/explosives_library/slot_");
        size_t n=strlen(nxSlotNames[i]);
        nxSlotNames[i][n]=digits[i/10];nxSlotNames[i][n+1]=digits[i%10];nxSlotNames[i][n+2]=0;
        HfExplosion slot={sizeof slot};
        slot.base=NX_PLACEHOLDER;slot.name=nxSlotNames[i];
        uint32_t type=hf->add_explosion(mod,&slot);
        if (!type) return NxFail("HellForge refused an explosion slot",i);
        if (!i) nxFirst=type;
        else if (type!=nxFirst+i) return NxFail("HellForge gave explosion slots that are not in a row",i);
    }
    nxReserved=1;
    return 1;
}

/* The slot's row in HellForge's table, or 0. Asked for each time: a reload of the tables may move it. */
static uintptr_t NxLive(const HfApi* hf,unsigned slot)
{
    if (!nxReserved || slot>=64) return 0;
    uintptr_t row=hf->explosion_row(nxFirst+slot);
    uint32_t id=0;
    if (!row || hf->read(row,&id,4) || id!=nxFirst+slot) return 0;
    return row;
}

/* A vanilla explosion's row, read through the game's own table. */
static int NxDonor(const HfApi* hf,uint32_t base,HfExplosionSettings* row)
{
    uintptr_t donor=0;uint32_t id=0;
    if (!base || base>=NX_NATIVE || hf->read(gameBase+NX_STATIC_TABLE+(uintptr_t)base*8,&donor,8) || !donor ||
        hf->read(donor,row,sizeof *row)) return 0;
    memcpy(&id,row,4);
    return id==base;
}

static int NxInstall(HfMod* mod)
{
    const HfApi* hf=HF_API(mod);
    size_t image=0;
    if (!nxReserved) return 0; /* the reason is the one NxReserve left */
    gameBase=hf->module_base("game.dll",&image);
    if (!gameBase || image!=IMAGE_SIZE) return NxFail("unsupported game image",0);
    for (unsigned i=1;i<NX_NATIVE;i++)
    {
        uintptr_t row=0;uint32_t id=0;
        if (hf->read(gameBase+NX_STATIC_TABLE+(uintptr_t)i*8,&row,8) || !row || hf->read(row,&id,4) || id!=i)
            return NxFail("native explosion row not ready",i);
    }
    for (unsigned i=0;i<64;i++)
        if (!NxLive(hf,i)) return NxFail("an explosion slot has no row in HellForge's table",i);
    nxReady=1;nxFailure="ready";nxFailureRva=0;
    hf->log(mod,"Explosives Library registry: 64 slots in HellForge's explosion table, explosion types %u to %u; no game code patched",nxFirst,nxFirst+63);
    return 1;
}
