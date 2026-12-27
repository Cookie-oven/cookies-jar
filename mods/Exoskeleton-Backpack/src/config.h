/* Exo-K (cookie.exo-k): what is fixed at build time. Every tunable number lives in exo-k-settings.txt (the mod's
 * folder), reread while the game runs; its defaults are ExoDefaults in exo_core.h. */
#pragma once

#define EXO_VERSION "1.0.11"
#define EXO_CODE "DLRLRR"                       /* Down Left Right Left Right Right; checked against every code at mission start */
#define EXO_NAME "cookie/exo_k/"
#define EXO_ICON EXO_NAME "icons/exo_k"   /* 0.0.41: the stratagem's icon; the pack shows it too (IconFix) */
#define EXO_ICON_GROUND EXO_NAME "icons/exo_k_ground"   /* 0.0.90: the ground / pod marker icon (white skeleton, no badge; the icon session's pick 12-02) */
#define EXO_CALLED "Destrier"                    /* 1.0.0: its name after the designation, in one place */
#define EXO_TITLE "EXO-K " EXO_CALLED
#define EXO_SETTINGS_FILE "exo-k-settings.txt"
#define EXO_MODEL EXO_NAME "pack_model"         /* the Jump Pack's unit without its thrusters: data/3e78581fdab81a73.patch_0, built by _tools/build_exo_pack.py */
#define EXO_FLAME 0x1D5B667C928CAC38ull         /* the one particle effect in the Jump Pack's package: the thruster flame (hd2q) */

/* Our own heading in the stratagem picker, shared by every cookie stratagem: the same fully qualified name and the same
 * definition in each mod that registers it (Flak-Cannon, Expendable-Leadwall, Optical-Arms-Fix, TOX14-Avenger). */
#define EXO_HEADING_NAME "cookie:new_stratagems"
#define EXO_HEADING_TITLE "New Stratagems"
#define EXO_HEADING_ORDER 10
#define EXO_PICKER_ORDER 9                      /* its place under that heading (lower first) */

#define EXO_JUMP_RACK 0x61353DF120F27732ull     /* the LIFT-850 Jump Pack's hellpod rack (mappings/references.json podRacks) */
#define EXO_SUPPORT_HELLPOD 0x73F8498BFFDCF415ull /* the hellpod support gear comes in (payload[1], as our other stratagems) */
#define EXO_AVATAR 0x4D1C334D294DFA97ull        /* a Helldiver's body (avatar entity resource) */
