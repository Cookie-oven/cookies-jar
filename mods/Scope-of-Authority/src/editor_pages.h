/* Generated (tools/geneditor.py) from editor-catalog.json / game-icons.bin (HellForge editor 0.4.1, build 25480438). */
#define ED_ICON_COUNT 2u
static const char kEdObjects[] =
/* 2.24.5: the G-11 Caltrops' page (throwables), after the two templates so format 2 adds it too */
    "{\"id\":\"scope-of-authority/template/148\",\"name\":\"Scope of Authority template 148\",\"category\":\"soa-template\",\"subtitle\":null,\"icon\":\"stratagem\",\"tone\":\"\",\"search\":\"\",\"page\":[{\"title\":\"Supply\",\"key\":\"c|i"
    "dentity:deposit\",\"flat\":true,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Supply\",\"key\":\"c|identity:deposit|Supply\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Backpack reloads\",\"cat\":\"soa-template\""
    ",\"target\":\"scope-of-authority/template/148\",\"key\":\"deposit.capacity\",\"component\":\"DepositComponentData\",\"ref\":\"0x96DFC6542AA22980\",\"offset\":0,\"type\":\"u32\",\"min\":1,\"max\":1023,\"unit\":\"reloads\",\"applies\""
    ":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|DepositComponentData:0x96DFC6542AA22980:0\"},{\"label\":\"Backpack reloads at call-in (-1 = full)\",\"cat\":\"soa-template\",\"target\":\"s"
    "cope-of-authority/template/148\",\"key\":\"deposit.start_amount\",\"component\":\"DepositComponentData\",\"ref\":\"0x96DFC6542AA22980\",\"offset\":4,\"type\":\"i32\",\"min\":-1,\"max\":1023,\"unit\":\"reloads\",\"applies\":\"respa"
    "wn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|DepositComponentData:0x96DFC6542AA22980:4\"},{\"label\":\"Backpack reloads from supply\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/"
    "template/148\",\"key\":\"deposit.refill_amount\",\"component\":\"DepositComponentData\",\"ref\":\"0x96DFC6542AA22980\",\"offset\":8,\"type\":\"u32\",\"min\":0,\"max\":1023,\"unit\":\"reloads\",\"applies\":\"respawn\",\"verified\":fal"
    "se,\"unverified\":true,\"shared\":false,\"link\":\"tpl|DepositComponentData:0x96DFC6542AA22980:8\"}]}]},{\"title\":\"Projectile\",\"key\":\"c|projectile\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Fl"
    "ight\",\"key\":\"c|projectile|Flight\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Projectile velocity\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"projectile.primary.velocity\","
    "\"component\":\"ProjectileSettings\",\"ref\":\"226\",\"offset\":32,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"m/s\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings"
    ":226:32\"},{\"label\":\"Projectile mass\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"projectile.primary.mass\",\"component\":\"ProjectileSettings\",\"ref\":\"226\",\"offset\":36,\"type\":\"f3"
    "2\",\"min\":null,\"max\":null,\"unit\":\"g\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:226:36\"},{\"label\":\"Projectile drag\",\"cat\":\"soa-template\",\"target\":\"s"
    "cope-of-authority/template/148\",\"key\":\"projectile.primary.drag\",\"component\":\"ProjectileSettings\",\"ref\":\"226\",\"offset\":40,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":f"
    "alse,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:226:40\"},{\"label\":\"Projectile gravity\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"projectile.primary.gra"
    "vity\",\"component\":\"ProjectileSettings\",\"ref\":\"226\",\"offset\":44,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|Projectil"
    "eSettings:226:44\"},{\"label\":\"Pellet count\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"projectile.primary.pellet_count\",\"component\":\"ProjectileSettings\",\"ref\":\"226\",\"offset\""
    ":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"/shot\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:226:28\"},{\"label\":\"Penetration slowdown\",\"cat\":\"so"
    "a-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"projectile.primary.penetration_slowdown\",\"component\":\"ProjectileSettings\",\"ref\":\"226\",\"offset\":64,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit"
    "\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:226:64\"}]},{\"title\":\"Direct hit\",\"key\":\"c|projectile|Direct hit\",\"fold\":false,\"prefix\":null,\""
    "rows\":[{\"label\":\"Standard damage\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.standard_damage\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":4,\"type\":\"i32\",\"m"
    "in\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:4\"},{\"label\":\"Durable damage\",\"cat\":\"soa-template\",\"target\":\"scope-of-author"
    "ity/template/148\",\"key\":\"damage.primary.durable_damage\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":8,\"type\":\"i32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":tru"
    "e,\"shared\":true,\"link\":\"tpl|DamageInfo:228:8\"},{\"label\":\"Armor penetration: direct\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.ap_direct\",\"component\":\"Damage"
    "Info\",\"ref\":\"228\",\"offset\":12,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:12\"},{\"label\":\"Armor penetratio"
    "n: slight angle\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.ap_slight\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":16,\"type\":\"u32\",\"min\":null,\"max\":null,\"u"
    "nit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:16\"},{\"label\":\"Armor penetration: large angle\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/t"
    "emplate/148\",\"key\":\"damage.primary.ap_large\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":20,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\""
    ":true,\"link\":\"tpl|DamageInfo:228:20\"},{\"label\":\"Armor penetration: extreme angle\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.ap_extreme\",\"component\":\"DamageI"
    "nfo\",\"ref\":\"228\",\"offset\":24,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:24\"},{\"label\":\"Demolition\",\"cat\""
    ":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.demolition\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\""
    "now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:28\"},{\"label\":\"Stagger\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.stagger\","
    "\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":32,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:32\"},{\"label"
    "\":\"Push force\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.push_force\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":36,\"type\":\"u32\",\"min\":null,\"max\":null,\"un"
    "it\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:36\"},{\"label\":\"Status 1 strength\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\""
    "key\":\"damage.primary.status_1_strength\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":48,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":tru"
    "e,\"link\":\"tpl|DamageInfo:228:48\",\"slot\":1,\"slots\":\"damage.primary.\"},{\"label\":\"Status 2 strength\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.status_2_strengt"
    "h\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":56,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:56\",\"slo"
    "t\":2,\"slots\":\"damage.primary.\"},{\"label\":\"Status 3 strength\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.status_3_strength\",\"component\":\"DamageInfo\",\"ref\":\"22"
    "8\",\"offset\":64,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:64\",\"slot\":3,\"slots\":\"damage.primary.\"},{\"lab"
    "el\":\"Status 4 strength\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"damage.primary.status_4_strength\",\"component\":\"DamageInfo\",\"ref\":\"228\",\"offset\":72,\"type\":\"f32\",\"min\":0,\""
    "max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:228:72\",\"slot\":4,\"slots\":\"damage.primary.\"}]}]},{\"title\":\"Handling / Fire\",\"key\":\"c|fi"
    "re\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Handling\",\"key\":\"c|fire|Handling\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Ergonomics\",\"cat\":\"soa-template\",\"target\":\"scope-of-author"
    "ity/template/148\",\"key\":\"weapon.ergonomics\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":356,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":"
    "true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:356\"},{\"label\":\"Sway multiplier\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"wea"
    "pon.sway\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":104,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared"
    "\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:104\"},{\"label\":\"Horizontal spread\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.horizontal_spread\",\"comp"
    "onent\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":84,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"mrad\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tp"
    "l|WeaponDataComponentData:0x9F80D67A12A7E40F:84\"},{\"label\":\"Vertical spread\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.vertical_spread\",\"component\":\"WeaponDataCompo"
    "nentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":88,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"mrad\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentDa"
    "ta:0x9F80D67A12A7E40F:88\"},{\"label\":\"Drift horizontal recoil\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.recoil_drift_horizontal\",\"component\":\"WeaponDataComponentDat"
    "a\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":0,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0"
    "x9F80D67A12A7E40F:0\"},{\"label\":\"Drift vertical recoil\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.recoil_drift_vertical\",\"component\":\"WeaponDataComponentData\",\"ref\":"
    "\"0x9F80D67A12A7E40F\",\"offset\":4,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A"
    "12A7E40F:4\"},{\"label\":\"Climb horizontal recoil\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.recoil_climb_horizontal\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F"
    "80D67A12A7E40F\",\"offset\":28,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7"
    "E40F:28\"},{\"label\":\"Climb vertical recoil\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.recoil_climb_vertical\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A1"
    "2A7E40F\",\"offset\":32,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:32"
    "\"},{\"label\":\"Third-person reticle\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.third_person_reticle\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\","
    "\"offset\":400,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:400\",\"values\":[{"
    "\"value\":3,\"label\":\"No reticle (3): APW-1 Anti-Materiel Rifle\"},{\"value\":4,\"label\":\"Assault rifle (4): StA-52 Assault Rifle, AR-11 Arbitrator +55 more\"},{\"value\":5,\"label\":\"Style 5 (5): MA5C Assault Ri"
    "fle\"},{\"value\":6,\"label\":\"Pump shotgun (6): SG-88 Break-Action Shotgun\"},{\"value\":8,\"label\":\"Pistol (8): P-11 Stim Pistol, P-34 Breacher +1 more\"},{\"value\":9,\"label\":\"Revolver (9): LAS-13 Trident, LAS"
    "-17 Double-Edge Sickle +2 more\"},{\"value\":10,\"label\":\"Laser (10): LAS-12 Sai, LAS-16 Sickle +3 more\"},{\"value\":12,\"label\":\"Laser pulse cannon (12): LAS-99 Quasar Cannon\"},{\"value\":14,\"label\":\"Style 14"
    " (14): 40-K Meltagun, PLAS-45 Epoch\"},{\"value\":15,\"label\":\"Railgun (15): RS-422 Railgun, PLAS-101 Purifier +3 more\"},{\"value\":16,\"label\":\"Javelin (16): P-33 Missile Pistol, P-92 Warrant +2 more\"},{\"va"
    "lue\":17,\"label\":\"Throwable (17): CQC-19 Stun Lance, CQC-2 Saber +8 more\"}]}]},{\"title\":\"Fire\",\"key\":\"c|fire|Fire\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Fire rate\",\"cat\":\"soa-template\",\"target\":"
    "\"scope-of-authority/template/148\",\"key\":\"weapon.fire_rate\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":8,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"rpm\",\"applies\":\""
    "respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|ProjectileWeaponComponentData:0x9F80D67A12A7E40F:8\"},{\"label\":\"Stationary while firing\",\"cat\":\"soa-template\",\"target\":\"scope-of-au"
    "thority/template/148\",\"key\":\"weapon.stationary_while_firing\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":387,\"type\":\"u8\",\"min\":0,\"max\":1,\"unit\":null,\"applies\":\"respawn\",\""
    "verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:387\",\"values\":[{\"value\":0,\"label\":\"No\"},{\"value\":1,\"label\":\"Yes\"}]}]},{\"title\":\"Fire mode\",\"key\":"
    "\"c|fire|Fire mode\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Fire mode 1 (default)\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"fire_mode.modes.1\",\"component\":\"WeaponData"
    "ComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":144,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataCompone"
    "ntData:0x9F80D67A12A7E40F:144\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Fire mode 2\",\"cat\":\"soa-templat"
    "e\",\"target\":\"scope-of-authority/template/148\",\"key\":\"fire_mode.modes.2\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":148,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"ap"
    "plies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:148\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"val"
    "ue\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Fire mode 3\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"fire_mode.modes.3\",\"component\":\"WeaponDataComponentD"
    "ata\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":152,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9"
    "F80D67A12A7E40F:152\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Burst rounds\",\"cat\":\"soa-template\",\"targe"
    "t\":\"scope-of-authority/template/148\",\"key\":\"fire_mode.burst_rounds\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":140,\"type\":\"u32\",\"min\":1,\"max\":10,\"unit\":\"rnd\",\"applies\":\""
    "respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:140\"},{\"label\":\"Rate of fire X\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/templ"
    "ate/148\",\"key\":\"fire_rate.modes.x\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":4,\"type\":\"f32\",\"min\":0,\"max\":3000,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"u"
    "nverified\":true,\"shared\":false,\"link\":\"tpl|ProjectileWeaponComponentData:0x9F80D67A12A7E40F:4\"},{\"label\":\"Rate of fire Y\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon."
    "fire_rate\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":8,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shar"
    "ed\":false,\"link\":\"tpl|ProjectileWeaponComponentData:0x9F80D67A12A7E40F:8\"},{\"label\":\"Rate of fire Z\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"fire_rate.modes.z\",\"componen"
    "t\":\"ProjectileWeaponComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":12,\"type\":\"f32\",\"min\":0,\"max\":3000,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|"
    "ProjectileWeaponComponentData:0x9F80D67A12A7E40F:12\"},{\"label\":\"Left weapon function\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon_function.left\",\"component\":\"WeaponDa"
    "taComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":184,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataCompo"
    "nentData:0x9F80D67A12A7E40F:184\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":2,\"label\":\"Rate of fire\"},{\"value\":8,\"label\":\"Programmable ammo\"},{\"value\":3,\"label\":\"Fire mode\"}]},{\"label\":\"Right weapo"
    "n function\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon_function.right\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":188,\"type\":\"u32\",\"mi"
    "n\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x9F80D67A12A7E40F:188\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"v"
    "alue\":2,\"label\":\"Rate of fire\"},{\"value\":8,\"label\":\"Programmable ammo\"},{\"value\":3,\"label\":\"Fire mode\"}]}]}]},{\"title\":\"Ammunition\",\"key\":\"c|ammo\",\"flat\":true,\"plain\":false,\"prefix\":null,\"subs\":[{\"tit"
    "le\":\"Ammunition\",\"key\":\"c|ammo|Ammunition\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Capacity\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"weapon.capacity\",\"component\":\"W"
    "eaponMagazineComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":136,\"type\":\"u32\",\"min\":null,\"max\":2047,\"unit\":\"rnd\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|We"
    "aponMagazineComponentData:0x9F80D67A12A7E40F:136\"},{\"label\":\"Spare magazines\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"magazine.spare_magazines\",\"component\":\"WeaponMagazi"
    "neComponentData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":148,\"type\":\"u32\",\"min\":0,\"max\":31,\"unit\":\"mag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponMagazineComp"
    "onentData:0x9F80D67A12A7E40F:148\"},{\"label\":\"Starting magazines\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"magazine.starting_magazines\",\"component\":\"WeaponMagazineComponen"
    "tData\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":140,\"type\":\"u32\",\"min\":0,\"max\":31,\"unit\":\"mag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponMagazineComponentData:"
    "0x9F80D67A12A7E40F:140\"},{\"label\":\"Magazines from supply\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"magazine.magazines_from_supply\",\"component\":\"WeaponMagazineComponentDat"
    "a\",\"ref\":\"0x9F80D67A12A7E40F\",\"offset\":144,\"type\":\"u32\",\"min\":0,\"max\":31,\"unit\":\"mag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponMagazineComponentData:0x9F"
    "80D67A12A7E40F:144\"},{\"label\":\"Reload duration override (0 = native)\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"reload.duration\",\"component\":\"WeaponReloadComponentData\",\"r"
    "ef\":\"0x9F80D67A12A7E40F\",\"offset\":56,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"s\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponReloadComponentData:0x9F80D67"
    "A12A7E40F:56\"}]}]},{\"title\":\"Hellpod / Call-in\",\"key\":\"c|call_in\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Call-in\",\"key\":\"c|call_in|Call-in\",\"fold\":false,\"prefix\":null,\"rows\":[{\"lab"
    "el\":\"Cooldown\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"stratagem.cooldown\",\"component\":\"StratagemDefinition\",\"ref\":\"148\",\"offset\":104,\"type\":\"f32\",\"min\":null,\"max\":null,"
    "\"unit\":\"s\",\"applies\":\"mission\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|StratagemDefinition:148:104\"},{\"label\":\"Mission uses (next launch)\",\"cat\":\"soa-template\",\"target\":\"scope-of-"
    "authority/template/148\",\"key\":\"stratagem.max_uses\",\"component\":\"StratagemDefinition\",\"ref\":\"148\",\"offset\":80,\"type\":\"u32\",\"min\":1,\"max\":100,\"unit\":\"uses\",\"applies\":\"mission\",\"verified\":false,\"unverifi"
    "ed\":true,\"shared\":true,\"link\":\"tpl|StratagemDefinition:148:80\",\"unlimited\":true},{\"label\":\"Call-in time\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"stratagem.call_in_time\","
    "\"component\":\"StratagemDefinition\",\"ref\":\"148\",\"offset\":84,\"type\":\"f32\",\"min\":0,\"max\":60,\"unit\":\"s\",\"applies\":\"mission\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|StratagemDefinition:"
    "148:84\"},{\"label\":\"Charges refill (rearm pool)\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/148\",\"key\":\"stratagem.rearm_pool\",\"component\":\"StratagemDefinition\",\"ref\":\"148\",\"offset\":200,"
    "\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"mission\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|StratagemDefinition:148:200\",\"values\":[{\"value\":0,\"label\":\"Own cooldown "
    "(mission uses)\"},{\"value\":49,\"label\":\"Eagle Rearm pool (charges)\"}]}]},{\"title\":\"Hellpod\",\"key\":\"c|call_in|Hellpod\",\"fold\":true,\"prefix\":\"Hellpod\",\"rows\":[{\"label\":\"Items spawned\",\"cat\":\"soa-template\""
    ",\"target\":\"scope-of-authority/template/148\",\"key\":\"payload.spawn_count\",\"component\":\"HellpodRackComponentData\",\"ref\":\"0xDDEE9646723E09D3\",\"offset\":556,\"type\":\"u32\",\"min\":1,\"max\":4,\"unit\":\"items\",\"appl"
    "ies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|HellpodRackComponentData:0xDDEE9646723E09D3:556\"}]}]}],\"notOffered\":\"A weapon function (programmable ammo) switches to Weap"
    "onFunctionProjectileType; the base member is only the default function's projectile.\",\"sprite\":\"GR-8 Recoilless Rifle\",\"detail\":null},{\"id\":\"scope-of-authority/template/146\",\"name\":\"Scope of Authority"
    " template 146\",\"category\":\"soa-template\",\"subtitle\":null,\"icon\":\"stratagem\",\"tone\":\"\",\"search\":\"\",\"page\":[{\"title\":\"Projectile\",\"key\":\"c|projectile\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\""
    "title\":\"Flight\",\"key\":\"c|projectile|Flight\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Projectile velocity\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"projectile.primary."
    "velocity\",\"component\":\"ProjectileSettings\",\"ref\":\"133\",\"offset\":32,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"m/s\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|Projecti"
    "leSettings:133:32\"},{\"label\":\"Projectile mass\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"projectile.primary.mass\",\"component\":\"ProjectileSettings\",\"ref\":\"133\",\"offset\":36,"
    "\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"g\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:133:36\"},{\"label\":\"Projectile drag\",\"cat\":\"soa-template\",\""
    "target\":\"scope-of-authority/template/146\",\"key\":\"projectile.primary.drag\",\"component\":\"ProjectileSettings\",\"ref\":\"133\",\"offset\":40,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"v"
    "erified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:133:40\"},{\"label\":\"Projectile gravity\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"projectile.p"
    "rimary.gravity\",\"component\":\"ProjectileSettings\",\"ref\":\"133\",\"offset\":44,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl"
    "|ProjectileSettings:133:44\"},{\"label\":\"Pellet count\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"projectile.primary.pellet_count\",\"component\":\"ProjectileSettings\",\"ref\":\"133"
    "\",\"offset\":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"/shot\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:133:28\"},{\"label\":\"Projectile lifetime\","
    "\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"projectile.primary.lifetime\",\"component\":\"ProjectileSettings\",\"ref\":\"133\",\"offset\":52,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\""
    "s\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:133:52\"},{\"label\":\"Penetration slowdown\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/1"
    "46\",\"key\":\"projectile.primary.penetration_slowdown\",\"component\":\"ProjectileSettings\",\"ref\":\"133\",\"offset\":64,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unveri"
    "fied\":true,\"shared\":true,\"link\":\"tpl|ProjectileSettings:133:64\"}]},{\"title\":\"Direct hit\",\"key\":\"c|projectile|Direct hit\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Standard damage\",\"cat\":\"soa-templa"
    "te\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.standard_damage\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":4,\"type\":\"i32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"ve"
    "rified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:4\"},{\"label\":\"Durable damage\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.durable_dam"
    "age\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":8,\"type\":\"i32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:8\"},{\"la"
    "bel\":\"Armor penetration: direct\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.ap_direct\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":12,\"type\":\"u32\",\"min\":nu"
    "ll,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:12\"},{\"label\":\"Armor penetration: slight angle\",\"cat\":\"soa-template\",\"target\":\"sco"
    "pe-of-authority/template/146\",\"key\":\"damage.primary.ap_slight\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":16,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverif"
    "ied\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:16\"},{\"label\":\"Armor penetration: large angle\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.ap_large\",\"compo"
    "nent\":\"DamageInfo\",\"ref\":\"383\",\"offset\":20,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:20\"},{\"label\":\"Arm"
    "or penetration: extreme angle\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.ap_extreme\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":24,\"type\":\"u32\",\"min\":nul"
    "l,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:24\"},{\"label\":\"Demolition\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/templa"
    "te/146\",\"key\":\"damage.primary.demolition\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":tr"
    "ue,\"link\":\"tpl|DamageInfo:383:28\"},{\"label\":\"Stagger\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.stagger\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":32,\"t"
    "ype\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:32\"},{\"label\":\"Push force\",\"cat\":\"soa-template\",\"target\":\"scope"
    "-of-authority/template/146\",\"key\":\"damage.primary.push_force\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":36,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverifi"
    "ed\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:36\"},{\"label\":\"Status 1 strength\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.status_1_strength\",\"component\""
    ":\"DamageInfo\",\"ref\":\"383\",\"offset\":48,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:48\",\"slot\":1,\"slots\":\""
    "damage.primary.\"},{\"label\":\"Status 2 strength\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.status_2_strength\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":56"
    ",\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:56\",\"slot\":2,\"slots\":\"damage.primary.\"},{\"label\":\"Status 3 "
    "strength\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.status_3_strength\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":64,\"type\":\"f32\",\"min\":0,\"max\":1000,\"uni"
    "t\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:64\",\"slot\":3,\"slots\":\"damage.primary.\"},{\"label\":\"Status 4 strength\",\"cat\":\"soa-template\",\"targe"
    "t\":\"scope-of-authority/template/146\",\"key\":\"damage.primary.status_4_strength\",\"component\":\"DamageInfo\",\"ref\":\"383\",\"offset\":72,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified"
    "\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|DamageInfo:383:72\",\"slot\":4,\"slots\":\"damage.primary.\"}]}]},{\"title\":\"Handling / Fire\",\"key\":\"c|fire\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\""
    ":[{\"title\":\"Handling\",\"key\":\"c|fire|Handling\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Ergonomics\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.ergonomics\",\"compon"
    "ent\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":356,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|W"
    "eaponDataComponentData:0x35A61296619CC47E:356\"},{\"label\":\"Sway multiplier\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.sway\",\"component\":\"WeaponDataComponentData\",\"re"
    "f\":\"0x35A61296619CC47E\",\"offset\":104,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61"
    "296619CC47E:104\"},{\"label\":\"Horizontal spread\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.horizontal_spread\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A612966"
    "19CC47E\",\"offset\":84,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"mrad\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:84\"},{"
    "\"label\":\"Vertical spread\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.vertical_spread\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":88,\"t"
    "ype\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"mrad\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:88\"},{\"label\":\"Drift horizont"
    "al recoil\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.recoil_drift_horizontal\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":0,\"type\":\"f3"
    "2\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:0\"},{\"label\":\"Drift vertical reco"
    "il\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.recoil_drift_vertical\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":4,\"type\":\"f32\",\"min\":"
    "null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:4\"},{\"label\":\"Climb horizontal recoil\",\"ca"
    "t\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.recoil_climb_horizontal\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":28,\"type\":\"f32\",\"min\":null"
    ",\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:28\"},{\"label\":\"Climb vertical recoil\",\"cat\":\"s"
    "oa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.recoil_climb_vertical\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":32,\"type\":\"f32\",\"min\":null,\"max\":"
    "null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:32\"},{\"label\":\"Third-person reticle\",\"cat\":\"soa-templ"
    "ate\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.third_person_reticle\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":400,\"type\":\"u32\",\"min\":null,\"max\":null,\"un"
    "it\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:400\",\"values\":[{\"value\":3,\"label\":\"No reticle (3): APW-1 Anti-Mater"
    "iel Rifle\"},{\"value\":4,\"label\":\"Assault rifle (4): StA-52 Assault Rifle, AR-11 Arbitrator +55 more\"},{\"value\":5,\"label\":\"Style 5 (5): MA5C Assault Rifle\"},{\"value\":6,\"label\":\"Pump shotgun (6): SG-88 B"
    "reak-Action Shotgun\"},{\"value\":8,\"label\":\"Pistol (8): P-11 Stim Pistol, P-34 Breacher +1 more\"},{\"value\":9,\"label\":\"Revolver (9): LAS-13 Trident, LAS-17 Double-Edge Sickle +2 more\"},{\"value\":10,\"label"
    "\":\"Laser (10): LAS-12 Sai, LAS-16 Sickle +3 more\"},{\"value\":12,\"label\":\"Laser pulse cannon (12): LAS-99 Quasar Cannon\"},{\"value\":14,\"label\":\"Style 14 (14): 40-K Meltagun, PLAS-45 Epoch\"},{\"value\":15,\""
    "label\":\"Railgun (15): RS-422 Railgun, PLAS-101 Purifier +3 more\"},{\"value\":16,\"label\":\"Javelin (16): P-33 Missile Pistol, P-92 Warrant +2 more\"},{\"value\":17,\"label\":\"Throwable (17): CQC-19 Stun Lance,"
    " CQC-2 Saber +8 more\"}]}]},{\"title\":\"Fire\",\"key\":\"c|fire|Fire\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Fire rate\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.fir"
    "e_rate\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":8,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\""
    ":false,\"link\":\"tpl|ProjectileWeaponComponentData:0x35A61296619CC47E:8\"},{\"label\":\"Stationary while firing\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon.stationary_whil"
    "e_firing\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":387,\"type\":\"u8\",\"min\":0,\"max\":1,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"li"
    "nk\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:387\",\"values\":[{\"value\":0,\"label\":\"No\"},{\"value\":1,\"label\":\"Yes\"}]}]},{\"title\":\"Fire mode\",\"key\":\"c|fire|Fire mode\",\"fold\":false,\"prefix\":null,\"rows"
    "\":[{\"label\":\"Fire mode 1 (default)\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"fire_mode.modes.1\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":"
    "144,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:144\",\"values\":[{\"value\":0"
    ",\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Fire mode 2\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\""
    ":\"fire_mode.modes.2\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":148,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,"
    "\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:148\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}"
    "]},{\"label\":\"Fire mode 3\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"fire_mode.modes.3\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":152,\"type\""
    ":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:152\",\"values\":[{\"value\":0,\"label\":\""
    "None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Burst rounds\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"fire_mo"
    "de.burst_rounds\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":140,\"type\":\"u32\",\"min\":1,\"max\":10,\"unit\":\"rnd\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\""
    ":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:140\"},{\"label\":\"Left weapon function\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon_function.left\",\"compon"
    "ent\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":184,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|W"
    "eaponDataComponentData:0x35A61296619CC47E:184\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":2,\"label\":\"Rate of fire\"},{\"value\":8,\"label\":\"Programmable ammo\"},{\"value\":3,\"label\":\"Fire mode\"}]},{\"label"
    "\":\"Right weapon function\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"weapon_function.right\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":188,\"t"
    "ype\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponDataComponentData:0x35A61296619CC47E:188\",\"values\":[{\"value\":0,\"labe"
    "l\":\"None\"},{\"value\":2,\"label\":\"Rate of fire\"},{\"value\":8,\"label\":\"Programmable ammo\"},{\"value\":3,\"label\":\"Fire mode\"}]}]}]},{\"title\":\"Heat / Charge\",\"key\":\"c|heat\",\"flat\":false,\"plain\":false,\"prefix\":"
    "null,\"subs\":[{\"title\":\"Heat\",\"key\":\"c|heat|Heat\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Overheat threshold\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heat.capacity\","
    "\"component\":\"WeaponHeatComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":96,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"heat\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"lin"
    "k\":\"tpl|WeaponHeatComponentData:0x35A61296619CC47E:96\"},{\"label\":\"Heat per shot\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heat.heat_per_shot\",\"component\":\"WeaponHeatCompo"
    "nentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":116,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"heat units/shot\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHe"
    "atComponentData:0x35A61296619CC47E:116\"},{\"label\":\"Heat per second\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heat.heat_per_second\",\"component\":\"WeaponHeatComponentData\",\""
    "ref\":\"0x35A61296619CC47E\",\"offset\":120,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"heat units/second\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatCompone"
    "ntData:0x35A61296619CC47E:120\"},{\"label\":\"Cooling rate\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heat.cool_per_second\",\"component\":\"WeaponHeatComponentData\",\"ref\":\"0x35A6"
    "1296619CC47E\",\"offset\":128,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"heat units/second\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatComponentData:0x35A"
    "61296619CC47E:128\"},{\"label\":\"Cooling rate while overheated\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heat.cool_per_second_overheated\",\"component\":\"WeaponHeatComponentDat"
    "a\",\"ref\":\"0x35A61296619CC47E\",\"offset\":140,\"type\":\"f32\",\"min\":0.1,\"max\":1000,\"unit\":\"heat units/second\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatComp"
    "onentData:0x35A61296619CC47E:140\"}]},{\"title\":\"Wind-up\",\"key\":\"c|heat|Wind-up\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Wind-up: charge needed to fire\",\"cat\":\"soa-template\",\"target\":\"scope-of-auth"
    "ority/template/146\",\"key\":\"heat.firing_charge\",\"component\":\"WeaponHeatComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":148,\"type\":\"f32\",\"min\":0,\"max\":10000,\"unit\":null,\"applies\":\"respawn\",\"verified\""
    ":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatComponentData:0x35A61296619CC47E:148\"},{\"label\":\"Wind-up: charge gained per second\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/temp"
    "late/146\",\"key\":\"heat.charge_gain_per_second\",\"component\":\"WeaponHeatComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":152,\"type\":\"f32\",\"min\":0,\"max\":100000,\"unit\":\"charge/second\",\"applies\":\"respawn\""
    ",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatComponentData:0x35A61296619CC47E:152\"},{\"label\":\"Wind-up: charge lost per second (released)\",\"cat\":\"soa-template\",\"target\":\"sco"
    "pe-of-authority/template/146\",\"key\":\"heat.charge_loss_per_second\",\"component\":\"WeaponHeatComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":156,\"type\":\"f32\",\"min\":0,\"max\":100000,\"unit\":\"charge/second\""
    ",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatComponentData:0x35A61296619CC47E:156\"},{\"label\":\"Wind-up: charge resets after each shot\",\"cat\":\"soa-templat"
    "e\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heat.reset_charge_after_shot\",\"component\":\"WeaponHeatComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":160,\"type\":\"u8\",\"min\":0,\"max\":1,\"unit\":null"
    ",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatComponentData:0x35A61296619CC47E:160\",\"values\":[{\"value\":0,\"label\":\"No\"},{\"value\":1,\"label\":\"Yes\"}]}]},{\"ti"
    "tle\":\"Heatsinks\",\"key\":\"c|heat|Heatsinks\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Starting heatsinks\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heatsink.starting\",\"co"
    "mponent\":\"WeaponHeatComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":84,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"t"
    "pl|WeaponHeatComponentData:0x35A61296619CC47E:84\"},{\"label\":\"Heatsinks from supply\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heatsink.from_supply\",\"component\":\"WeaponHeat"
    "ComponentData\",\"ref\":\"0x35A61296619CC47E\",\"offset\":88,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatCompone"
    "ntData:0x35A61296619CC47E:88\"},{\"label\":\"Spare heatsinks\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"heatsink.spare\",\"component\":\"WeaponHeatComponentData\",\"ref\":\"0x35A61296"
    "619CC47E\",\"offset\":92,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|WeaponHeatComponentData:0x35A61296619CC47E:92\"}]}"
    "]},{\"title\":\"Hellpod / Call-in\",\"key\":\"c|call_in\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Call-in\",\"key\":\"c|call_in|Call-in\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Cooldown\",\""
    "cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"stratagem.cooldown\",\"component\":\"StratagemDefinition\",\"ref\":\"146\",\"offset\":104,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"s\",\"appl"
    "ies\":\"mission\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|StratagemDefinition:146:104\"},{\"label\":\"Mission uses (next launch)\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/templa"
    "te/146\",\"key\":\"stratagem.max_uses\",\"component\":\"StratagemDefinition\",\"ref\":\"146\",\"offset\":80,\"type\":\"u32\",\"min\":1,\"max\":100,\"unit\":\"uses\",\"applies\":\"mission\",\"verified\":false,\"unverified\":true,\"shared"
    "\":true,\"link\":\"tpl|StratagemDefinition:146:80\",\"unlimited\":true},{\"label\":\"Call-in time\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"stratagem.call_in_time\",\"component\":\"Str"
    "atagemDefinition\",\"ref\":\"146\",\"offset\":84,\"type\":\"f32\",\"min\":0,\"max\":60,\"unit\":\"s\",\"applies\":\"mission\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|StratagemDefinition:146:84\"},{\"label"
    "\":\"Charges refill (rearm pool)\",\"cat\":\"soa-template\",\"target\":\"scope-of-authority/template/146\",\"key\":\"stratagem.rearm_pool\",\"component\":\"StratagemDefinition\",\"ref\":\"146\",\"offset\":200,\"type\":\"u32\",\"mi"
    "n\":null,\"max\":null,\"unit\":null,\"applies\":\"mission\",\"verified\":false,\"unverified\":true,\"shared\":true,\"link\":\"tpl|StratagemDefinition:146:200\",\"values\":[{\"value\":0,\"label\":\"Own cooldown (mission uses)\"}"
    ",{\"value\":49,\"label\":\"Eagle Rearm pool (charges)\"}]}]},{\"title\":\"Hellpod\",\"key\":\"c|call_in|Hellpod\",\"fold\":true,\"prefix\":\"Hellpod\",\"rows\":[{\"label\":\"Items spawned\",\"cat\":\"soa-template\",\"target\":\"scope"
    "-of-authority/template/146\",\"key\":\"payload.spawn_count\",\"component\":\"HellpodRackComponentData\",\"ref\":\"0x67AC082FF6D142F3\",\"offset\":556,\"type\":\"u32\",\"min\":1,\"max\":4,\"unit\":\"items\",\"applies\":\"respawn\",\""
    "verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"tpl|HellpodRackComponentData:0x67AC082FF6D142F3:556\"}]}]}],\"notOffered\":null,\"sprite\":\"LAS-99 Quasar Cannon\",\"detail\":null},{\"id\":\"throwables/G"
    "-11 Caltrops\",\"name\":\"G-11 Caltrops\",\"category\":\"throwables\",\"subtitle\":\"Special\",\"group\":null,\"icon\":\"throwable\",\"tone\":null,\"search\":\"g-11 caltrops special throwables g-11 caltrops scope of authorit"
    "y \",\"notOffered\":null,\"sprite\":null,\"faction\":null,\"detail\":null,\"page\":[{\"title\":\"Throwable\",\"key\":\"c|identity:throwable\",\"flat\":true,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Throwable\",\"key\":\"c"
    "|identity:throwable|Throwable\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Arming delay\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.arming_delay\",\"component\":\"ExplosiveComponentData"
    "\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":8,\"type\":\"f32\",\"min\":0,\"max\":120,\"unit\":\"s\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ExplosiveComponentData:0"
    "x2968DEBA6D6C2F09:8\"},{\"label\":\"Explosion payload\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.explosion\",\"component\":\"ExplosiveComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":36,\""
    "type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ExplosiveComponentData:0x2968DEBA6D6C2F09:36\",\"pick\":\"explos"
    "ion\"},{\"label\":\"Fuse (explosion delay)\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.explosion_delay\",\"component\":\"ExplosiveComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":12,\"type\""
    ":\"f32\",\"min\":0.1,\"max\":120,\"unit\":\"s\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ExplosiveComponentData:0x2968DEBA6D6C2F09:12\"},{\"label\":\"Backward mo"
    "vement throw-strength penalty\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.backward_strength_penalty\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":76,\"type"
    "\":\"f32\",\"min\":0,\"max\":4,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:76\"},{\"label\":\"Forward movem"
    "ent throw-strength bonus\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.forward_strength_bonus\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":72,\"type\":\"f32\","
    "\"min\":0,\"max\":4,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:72\"},{\"label\":\"Launch curve maximum "
    "distance\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.launch_distance_max\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":16,\"type\":\"f32\",\"min\":0,\"max\":10000"
    ",\"unit\":\"m\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:16\"},{\"label\":\"Launch curve minimum distance\",\"cat\":"
    "\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.launch_distance_min\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":12,\"type\":\"f32\",\"min\":0,\"max\":10000,\"unit\":\"m\",\"app"
    "lies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:12\"},{\"label\":\"Launch speed override (0 uses curve)\",\"cat\":\"throwabl"
    "es\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.launch_speed_override\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":348,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"m/s\",\"applies\""
    ":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:348\"},{\"label\":\"Spin max X\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\""
    "key\":\"throwable.spin_max_x\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":36,\"type\":\"f32\",\"min\":-1000,\"max\":1000,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified"
    "\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:36\"},{\"label\":\"Spin max Y\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.spin_max_y\",\"component\":"
    "\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":40,\"type\":\"f32\",\"min\":-1000,\"max\":1000,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\""
    ":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:40\"},{\"label\":\"Spin max Z\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.spin_max_z\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DE"
    "BA6D6C2F09\",\"offset\":44,\"type\":\"f32\",\"min\":-1000,\"max\":1000,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6"
    "D6C2F09:44\"},{\"label\":\"Spin min X\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.spin_min_x\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":24,\"type\":\"f32\",\"mi"
    "n\":-1000,\"max\":1000,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:24\"},{\"label\":\"Spin min Y\",\"cat\""
    ":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.spin_min_y\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":28,\"type\":\"f32\",\"min\":-1000,\"max\":1000,\"unit\":null,\"applies"
    "\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:28\"},{\"label\":\"Spin min Z\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\""
    "key\":\"throwable.spin_min_z\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":32,\"type\":\"f32\",\"min\":-1000,\"max\":1000,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified"
    "\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:32\"},{\"label\":\"Count from supply\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.count_from_supply"
    "\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":108,\"type\":\"u32\",\"min\":0,\"max\":99,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":nu"
    "ll,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:108\"},{\"label\":\"Maximum carried\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.max_count\",\"component\":\"ThrowableComponentData\",\""
    "ref\":\"0x2968DEBA6D6C2F09\",\"offset\":104,\"type\":\"u32\",\"min\":0,\"max\":99,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x"
    "2968DEBA6D6C2F09:104\"},{\"label\":\"Starting count\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"throwable.starting_count\",\"component\":\"ThrowableComponentData\",\"ref\":\"0x2968DEBA6D6C2F09\",\"offset\":1"
    "00,\"type\":\"u32\",\"min\":0,\"max\":99,\"unit\":null,\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"also\":null,\"link\":\"soa|ThrowableComponentData:0x2968DEBA6D6C2F09:100\"}]}]},{\"title\":"
    "\"Grenade\",\"key\":\"c|soa-caltrops-grenade\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Explosion\",\"key\":\"c|soa-caltrops-grenade|Explosion\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Exp"
    "losion inner radius\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.inner_radius\",\"component\":\"ExplosionSettings\",\"ref\":\"230\",\"offset\":16,\"type\":\"f32\",\"min\":0,\"max\":150,"
    "\"unit\":\"m\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"ExplosionSettings::230:16\"},{\"label\":\"Explosion outer radius\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops"
    "\",\"key\":\"caltrops_grenade.explosion.outer_radius\",\"component\":\"ExplosionSettings\",\"ref\":\"230\",\"offset\":20,\"type\":\"f32\",\"min\":0,\"max\":150,\"unit\":\"m\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\""
    "shared\":true,\"also\":null,\"link\":\"ExplosionSettings::230:20\"},{\"label\":\"Explosion shockwave radius\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.shockwave_radius\",\"comp"
    "onent\":\"ExplosionSettings\",\"ref\":\"230\",\"offset\":24,\"type\":\"f32\",\"min\":0,\"max\":150,\"unit\":\"m\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"ExplosionSettings::230"
    ":24\"},{\"label\":\"Explosion shrapnel count\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.shrapnel_count\",\"component\":\"ExplosionSettings\",\"ref\":\"230\",\"offset\":80,\"type\":\""
    "u32\",\"min\":0,\"max\":512,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"ExplosionSettings::230:80\",\"note\":\"How many shrapnel projectiles or bomblets it "
    "throws. Every shot in the mission shares 2048 projectile slots, so very high counts can stop guns firing while they fly.\"},{\"label\":\"Explosion standard damage\",\"cat\":\"throwables\",\"target\":\"G-11 Caltro"
    "ps\",\"key\":\"caltrops_grenade.explosion.damage.standard_damage\",\"component\":\"DamageInfo\",\"ref\":\"408\",\"offset\":4,\"type\":\"i32\",\"min\":0,\"max\":20000,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\""
    ":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::408:4\"},{\"label\":\"Explosion durable damage\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.damage.durable_damage\",\"co"
    "mponent\":\"DamageInfo\",\"ref\":\"408\",\"offset\":8,\"type\":\"i32\",\"min\":0,\"max\":20000,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::408:8\"},{\"lab"
    "el\":\"Explosion armor penetration: direct\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.damage.ap_direct\",\"component\":\"DamageInfo\",\"ref\":\"408\",\"offset\":12,\"type\":\"u32\","
    "\"min\":0,\"max\":1000,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::408:12\"},{\"label\":\"Explosion armor penetration: slight angle\",\"cat\":\"thr"
    "owables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.damage.ap_slight\",\"component\":\"DamageInfo\",\"ref\":\"408\",\"offset\":16,\"type\":\"u32\",\"min\":0,\"max\":1000,\"unit\":\"AP\",\"applies\":\"now\",\"veri"
    "fied\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::408:16\"},{\"label\":\"Explosion armor penetration: large angle\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_gre"
    "nade.explosion.damage.ap_large\",\"component\":\"DamageInfo\",\"ref\":\"408\",\"offset\":20,\"type\":\"u32\",\"min\":0,\"max\":1000,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":nul"
    "l,\"link\":\"DamageInfo::408:20\"},{\"label\":\"Explosion armor penetration: extreme angle\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.damage.ap_extreme\",\"component\":\"Damag"
    "eInfo\",\"ref\":\"408\",\"offset\":24,\"type\":\"u32\",\"min\":0,\"max\":1000,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::408:24\"},{\"label\":\"Explosion"
    " demolition\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.damage.demolition\",\"component\":\"DamageInfo\",\"ref\":\"408\",\"offset\":28,\"type\":\"u32\",\"min\":0,\"max\":200,\"unit\":nul"
    "l,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::408:28\"},{\"label\":\"Explosion stagger\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_gre"
    "nade.explosion.damage.stagger\",\"component\":\"DamageInfo\",\"ref\":\"408\",\"offset\":32,\"type\":\"u32\",\"min\":0,\"max\":500,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,"
    "\"link\":\"DamageInfo::408:32\"},{\"label\":\"Explosion push force\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_grenade.explosion.damage.push_force\",\"component\":\"DamageInfo\",\"ref\":\"408\",\"offs"
    "et\":36,\"type\":\"u32\",\"min\":0,\"max\":5000,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::408:36\"}]}]},{\"title\":\"Caltrops\",\"key\":\"c|soa-caltro"
    "ps-mine\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Caltrop explosion\",\"key\":\"c|soa-caltrops-mine|Caltrop explosion\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Caltrop inner radius\","
    "\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.inner_radius\",\"component\":\"ExplosionSettings\",\"ref\":\"62\",\"offset\":16,\"type\":\"f32\",\"min\":0,\"max\":150,\"unit\":\"m\",\"applies\":\"now"
    "\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"ExplosionSettings::62:16\"},{\"label\":\"Caltrop outer radius\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explo"
    "sion.outer_radius\",\"component\":\"ExplosionSettings\",\"ref\":\"62\",\"offset\":20,\"type\":\"f32\",\"min\":0,\"max\":150,\"unit\":\"m\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":"
    "\"ExplosionSettings::62:20\"},{\"label\":\"Caltrop shockwave radius\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.shockwave_radius\",\"component\":\"ExplosionSettings\",\"ref\":\"62\","
    "\"offset\":24,\"type\":\"f32\",\"min\":0,\"max\":150,\"unit\":\"m\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"ExplosionSettings::62:24\"},{\"label\":\"Caltrop shrapnel count\","
    "\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.shrapnel_count\",\"component\":\"ExplosionSettings\",\"ref\":\"62\",\"offset\":80,\"type\":\"u32\",\"min\":0,\"max\":512,\"unit\":null,\"applies\":\""
    "now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"ExplosionSettings::62:80\",\"note\":\"How many shrapnel projectiles or bomblets it throws. Every shot in the mission shares 2048 p"
    "rojectile slots, so very high counts can stop guns firing while they fly.\"},{\"label\":\"Caltrop standard damage\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.damage.standar"
    "d_damage\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":4,\"type\":\"i32\",\"min\":0,\"max\":20000,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::"
    "646:4\"},{\"label\":\"Caltrop durable damage\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.damage.durable_damage\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":8,\"type\":\"i32\""
    ",\"min\":0,\"max\":20000,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::646:8\"},{\"label\":\"Caltrop armor penetration: direct\",\"cat\":\"throwables"
    "\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.damage.ap_direct\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":12,\"type\":\"u32\",\"min\":0,\"max\":1000,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":fals"
    "e,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::646:12\"},{\"label\":\"Caltrop armor penetration: slight angle\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion"
    ".damage.ap_slight\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":16,\"type\":\"u32\",\"min\":0,\"max\":1000,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"Dam"
    "ageInfo::646:16\"},{\"label\":\"Caltrop armor penetration: large angle\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.damage.ap_large\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"of"
    "fset\":20,\"type\":\"u32\",\"min\":0,\"max\":1000,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::646:20\"},{\"label\":\"Caltrop armor penetration: extr"
    "eme angle\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.damage.ap_extreme\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":24,\"type\":\"u32\",\"min\":0,\"max\":1000,\"unit\":\"AP\",\"a"
    "pplies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::646:24\"},{\"label\":\"Caltrop demolition\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.e"
    "xplosion.damage.demolition\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":28,\"type\":\"u32\",\"min\":0,\"max\":200,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"li"
    "nk\":\"DamageInfo::646:28\"},{\"label\":\"Caltrop stagger\",\"cat\":\"throwables\",\"target\":\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.damage.stagger\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":32,\"type\":"
    "\"u32\",\"min\":0,\"max\":500,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::646:32\"},{\"label\":\"Caltrop push force\",\"cat\":\"throwables\",\"target\":"
    "\"G-11 Caltrops\",\"key\":\"caltrops_mine.explosion.damage.push_force\",\"component\":\"DamageInfo\",\"ref\":\"646\",\"offset\":36,\"type\":\"u32\",\"min\":0,\"max\":5000,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverif"
    "ied\":true,\"shared\":true,\"also\":null,\"link\":\"DamageInfo::646:36\"}]}]}]},{\"id\":\"mod/scope-of-authority/sightliner\",\"name\":\"R-40 Sightliner\",\"category\":\"primary\",\"subtitle\":\"Marksman Rifle\",\"icon\":\"weapo"
    "n\",\"search\":\"r-40 sightliner marksman rifle primary scope of authority\",\"detail\":\"Added by Scope of Authority (its own records). Ammunition is the Standard magazine; the Extended magazine is set in r4"
    "0-sightliner.ini\",\"page\":[{\"title\":\"Projectile\",\"key\":\"c|projectile\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Flight\",\"key\":\"c|projectile|Flight\",\"fold\":false,\"prefix\":null,\"rows\":[{"
    "\"label\":\"Projectile velocity\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"projectile.velocity\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_SL@\",\"offset\":32,\"type\":\"f32\","
    "\"min\":null,\"max\":null,\"unit\":\"m/s\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_SL@:32\"},{\"label\":\"Projectile mass\",\"cat\":\"mod:giblett.scope-o"
    "f-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"projectile.mass\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_SL@\",\"offset\":36,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"g\",\"applies\":\"now\",\"verified\":"
    "false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_SL@:36\"},{\"label\":\"Projectile drag\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"projectile.drag"
    "\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_SL@\",\"offset\":40,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|Projec"
    "tileSettings:@PROJ_SL@:40\"},{\"label\":\"Projectile gravity\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"projectile.gravity\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_SL@"
    "\",\"offset\":44,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_SL@:44\"},{\"label\":\"Pellet count\""
    ",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"projectile.pellet_count\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_SL@\",\"offset\":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"un"
    "it\":\"/shot\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_SL@:28\"},{\"label\":\"Penetration slowdown\",\"cat\":\"mod:giblett.scope-of-authority\",\"targ"
    "et\":\"R-40 Sightliner\",\"key\":\"projectile.penetration_slowdown\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_SL@\",\"offset\":64,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verifie"
    "d\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_SL@:64\"}]},{\"title\":\"Direct hit\",\"key\":\"c|projectile|Direct hit\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Standard da"
    "mage\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.standard_damage\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":4,\"type\":\"i32\",\"min\":null,\"max\":null,\"unit\":nu"
    "ll,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:4\"},{\"label\":\"Durable damage\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"ke"
    "y\":\"damage.durable_damage\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":8,\"type\":\"i32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":"
    "\"mod|DamageInfo:@DMG_SL@:8\"},{\"label\":\"Armor penetration: direct\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.ap_direct\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\""
    "offset\":12,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:12\"},{\"label\":\"Armor penetration: slight ang"
    "le\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.ap_slight\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":16,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"app"
    "lies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:16\"},{\"label\":\"Armor penetration: large angle\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sight"
    "liner\",\"key\":\"damage.ap_large\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":20,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"l"
    "ink\":\"mod|DamageInfo:@DMG_SL@:20\"},{\"label\":\"Armor penetration: extreme angle\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.ap_extreme\",\"component\":\"DamageInfo\",\"ref"
    "\":\"@DMG_SL@\",\"offset\":24,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:24\"},{\"label\":\"Demolition\",\"ca"
    "t\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.demolition\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":"
    "\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:28\"},{\"label\":\"Stagger\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.stagger\""
    ",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":32,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:"
    "32\"},{\"label\":\"Push force\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.push_force\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":36,\"type\":\"u32\",\"min\":null,\"ma"
    "x\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:36\"},{\"label\":\"Status 1 strength\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":"
    "\"R-40 Sightliner\",\"key\":\"damage.status_1_strength\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":48,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":t"
    "rue,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:48\",\"slot\":1,\"slots\":\"damage.\"},{\"label\":\"Status 2 strength\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.status_2"
    "_strength\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":56,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInf"
    "o:@DMG_SL@:56\",\"slot\":2,\"slots\":\"damage.\"},{\"label\":\"Status 3 strength\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.status_3_strength\",\"component\":\"DamageInfo\",\"ref"
    "\":\"@DMG_SL@\",\"offset\":64,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:64\",\"slot\":3,\"slots\":\"damage."
    "\"},{\"label\":\"Status 4 strength\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"damage.status_4_strength\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_SL@\",\"offset\":72,\"type\":\"f32\",\"m"
    "in\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_SL@:72\",\"slot\":4,\"slots\":\"damage.\"}]}]},{\"title\":\"Handling / Fire\",\"key\":"
    "\"c|fire\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Handling\",\"key\":\"c|fire|Handling\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Ergonomics\",\"cat\":\"mod:giblett.scope-of-authority\",\"t"
    "arget\":\"R-40 Sightliner\",\"key\":\"weapon.ergonomics\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":356,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"ver"
    "ified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:356\"},{\"label\":\"Sway multiplier\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\""
    "key\":\"weapon.sway\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":104,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":tru"
    "e,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:104\"},{\"label\":\"Horizontal spread\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.horizontal_sp"
    "read\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":84,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"mrad\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false"
    ",\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:84\"},{\"label\":\"Vertical spread\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.vertical_spread\",\"component\":\"We"
    "aponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":88,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"mrad\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDa"
    "taComponentData:0x41F2DEF484634B59:88\"},{\"label\":\"Drift horizontal recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.recoil_drift_horizontal\",\"component\":\"WeaponD"
    "ataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":0,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponData"
    "ComponentData:0x41F2DEF484634B59:0\"},{\"label\":\"Drift vertical recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.recoil_drift_vertical\",\"component\":\"WeaponDataComp"
    "onentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":4,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataCompone"
    "ntData:0x41F2DEF484634B59:4\"},{\"label\":\"Climb horizontal recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.recoil_climb_horizontal\",\"component\":\"WeaponDataCompone"
    "ntData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":28,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponent"
    "Data:0x41F2DEF484634B59:28\"},{\"label\":\"Climb vertical recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.recoil_climb_vertical\",\"component\":\"WeaponDataComponentDat"
    "a\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":32,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:"
    "0x41F2DEF484634B59:32\"},{\"label\":\"Third-person reticle\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.third_person_reticle\",\"component\":\"WeaponDataComponentData\",\"ref"
    "\":\"0x41F2DEF484634B59\",\"offset\":400,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484"
    "634B59:400\",\"values\":[{\"value\":3,\"label\":\"No reticle (3): APW-1 Anti-Materiel Rifle\"},{\"value\":4,\"label\":\"Assault rifle (4): StA-52 Assault Rifle, AR-11 Arbitrator +55 more\"},{\"value\":5,\"label\":\"Style"
    " 5 (5): MA5C Assault Rifle\"},{\"value\":6,\"label\":\"Pump shotgun (6): SG-88 Break-Action Shotgun\"},{\"value\":8,\"label\":\"Pistol (8): P-11 Stim Pistol, P-34 Breacher +1 more\"},{\"value\":9,\"label\":\"Revolver ("
    "9): LAS-13 Trident, LAS-17 Double-Edge Sickle +2 more\"},{\"value\":10,\"label\":\"Laser (10): LAS-12 Sai, LAS-16 Sickle +3 more\"},{\"value\":12,\"label\":\"Laser pulse cannon (12): LAS-99 Quasar Cannon\"},{\"valu"
    "e\":14,\"label\":\"Style 14 (14): 40-K Meltagun, PLAS-45 Epoch\"},{\"value\":15,\"label\":\"Railgun (15): RS-422 Railgun, PLAS-101 Purifier +3 more\"},{\"value\":16,\"label\":\"Javelin (16): P-33 Missile Pistol, P-92"
    " Warrant +2 more\"},{\"value\":17,\"label\":\"Throwable (17): CQC-19 Stun Lance, CQC-2 Saber +8 more\"}]}]},{\"title\":\"Fire\",\"key\":\"c|fire|Fire\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Suppressed\",\"cat\":"
    "\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.suppressed\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":112,\"type\":\"u8\",\"min\":0,\"max\":1,\"unit\":n"
    "ull,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:112\",\"values\":[{\"value\":0,\"label\":\"No\"},{\"value\":1,\"label\":\"Yes\"}]},{\"la"
    "bel\":\"Stationary while firing\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.stationary_while_firing\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\""
    ",\"offset\":387,\"type\":\"u8\",\"min\":0,\"max\":1,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:387\",\"values\":[{\"value"
    "\":0,\"label\":\"No\"},{\"value\":1,\"label\":\"Yes\"}]}]},{\"title\":\"Fire mode\",\"key\":\"c|fire|Fire mode\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Fire mode 1 (default)\",\"cat\":\"mod:giblett.scope-of-authority\""
    ",\"target\":\"R-40 Sightliner\",\"key\":\"fire_mode.modes.1\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":144,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\""
    "verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:144\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Sin"
    "gle\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Fire mode 2\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"fire_mode.modes.2\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41"
    "F2DEF484634B59\",\"offset\":148,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:"
    "148\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Fire mode 3\",\"cat\":\"mod:giblett.scope-of-authority\",\"targ"
    "et\":\"R-40 Sightliner\",\"key\":\"fire_mode.modes.3\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":152,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verifi"
    "ed\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:152\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},"
    "{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Burst rounds\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"fire_mode.burst_rounds\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41"
    "F2DEF484634B59\",\"offset\":140,\"type\":\"u32\",\"min\":1,\"max\":10,\"unit\":\"rnd\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:140\""
    "},{\"label\":\"Rate of fire X\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"fire_rate.modes.x\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":"
    "4,\"type\":\"f32\",\"min\":0,\"max\":3000,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileWeaponComponentData:0x41F2DEF484634B59:4\"},{\"label\":\"Rate of f"
    "ire Y\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.fire_rate\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":8,\"type\":\"f32\",\"min\":n"
    "ull,\"max\":null,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileWeaponComponentData:0x41F2DEF484634B59:8\"},{\"label\":\"Rate of fire Z\",\"cat\":\"mod:g"
    "iblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"fire_rate.modes.z\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":12,\"type\":\"f32\",\"min\":0,\"max\":3000,\"unit"
    "\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileWeaponComponentData:0x41F2DEF484634B59:12\"},{\"label\":\"Left weapon function\",\"cat\":\"mod:giblett.scope-"
    "of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon_function.left\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x41F2DEF484634B59\",\"offset\":184,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"appl"
    "ies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x41F2DEF484634B59:184\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":2,\"label\":\"Rate of fire\"},{\"va"
    "lue\":8,\"label\":\"Programmable ammo\"}]}]}]},{\"title\":\"Ammunition\",\"key\":\"c|ammo\",\"flat\":true,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Standard magazine (Extended: r40-sightliner.ini)\",\"key\":\"c|ammo"
    "|Ammunition\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Capacity\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"weapon.capacity\",\"component\":\"WeaponMagazineComponentData\","
    "\"ref\":\"0x41F2DEF484634B59\",\"offset\":136,\"type\":\"u32\",\"min\":null,\"max\":2047,\"unit\":\"rnd\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x"
    "41F2DEF484634B59:136\"},{\"label\":\"Spare magazines\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"magazine.spare_magazines\",\"component\":\"WeaponMagazineComponentData\",\"ref\":\"0x"
    "41F2DEF484634B59\",\"offset\":148,\"type\":\"u32\",\"min\":null,\"max\":31,\"unit\":\"mag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x41F2DEF4846"
    "34B59:148\"},{\"label\":\"Starting magazines\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"magazine.starting_magazines\",\"component\":\"WeaponMagazineComponentData\",\"ref\":\"0x41F2D"
    "EF484634B59\",\"offset\":140,\"type\":\"u32\",\"min\":null,\"max\":31,\"unit\":\"mag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x41F2DEF484634B59"
    ":140\"},{\"label\":\"Magazines from supply\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"magazine.magazines_from_supply\",\"component\":\"WeaponMagazineComponentData\",\"ref\":\"0x41F2"
    "DEF484634B59\",\"offset\":144,\"type\":\"u32\",\"min\":null,\"max\":31,\"unit\":\"mag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x41F2DEF484634B5"
    "9:144\"},{\"label\":\"Reload duration override (0 = native)\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"R-40 Sightliner\",\"key\":\"reload.duration\",\"component\":\"WeaponReloadComponentData\",\"ref\":\"0x41F2"
    "DEF484634B59\",\"offset\":56,\"type\":\"f32\",\"min\":0,\"max\":120,\"unit\":\"s\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponReloadComponentData:0x41F2DEF484634B59:56\"}]"
    "}]}]},{\"id\":\"mod/scope-of-authority/mist\",\"name\":\"P-44 Mist\",\"category\":\"secondary\",\"subtitle\":\"Pistol\",\"icon\":\"weapon\",\"search\":\"p-44 mist pistol secondary scope of authority\",\"detail\":\"Added by Scop"
    "e of Authority (its own records)\",\"page\":[{\"title\":\"Projectile\",\"key\":\"c|projectile\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Flight\",\"key\":\"c|projectile|Flight\",\"fold\":false,\"prefix"
    "\":null,\"rows\":[{\"label\":\"Projectile velocity\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"projectile.velocity\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_MI@\",\"offset\":32,\"ty"
    "pe\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"m/s\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_MI@:32\"},{\"label\":\"Projectile mass\",\"cat\":\"mod:gible"
    "tt.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"projectile.mass\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_MI@\",\"offset\":36,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"g\",\"applies\":\"now\",\"verifi"
    "ed\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_MI@:36\"},{\"label\":\"Projectile drag\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"projectile.drag\","
    "\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_MI@\",\"offset\":40,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|Projecti"
    "leSettings:@PROJ_MI@:40\"},{\"label\":\"Projectile gravity\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"projectile.gravity\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_MI@\",\"offse"
    "t\":44,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_MI@:44\"},{\"label\":\"Pellet count\",\"cat\":\""
    "mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"projectile.pellet_count\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_MI@\",\"offset\":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"/shot\",\"a"
    "pplies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_MI@:28\"},{\"label\":\"Penetration slowdown\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist"
    "\",\"key\":\"projectile.penetration_slowdown\",\"component\":\"ProjectileSettings\",\"ref\":\"@PROJ_MI@\",\"offset\":64,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified"
    "\":true,\"shared\":false,\"link\":\"mod|ProjectileSettings:@PROJ_MI@:64\"}]},{\"title\":\"Direct hit\",\"key\":\"c|projectile|Direct hit\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Standard damage\",\"cat\":\"mod:gib"
    "lett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.standard_damage\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":4,\"type\":\"i32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verifi"
    "ed\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:4\"},{\"label\":\"Durable damage\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.durable_damage\",\"comp"
    "onent\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":8,\"type\":\"i32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:8\"},{\"l"
    "abel\":\"Armor penetration: direct\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.ap_direct\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":12,\"type\":\"u32\",\"min\":null,\"ma"
    "x\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:12\"},{\"label\":\"Armor penetration: slight angle\",\"cat\":\"mod:giblett.scope-of-author"
    "ity\",\"target\":\"P-44 Mist\",\"key\":\"damage.ap_slight\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":16,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":tr"
    "ue,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:16\"},{\"label\":\"Armor penetration: large angle\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.ap_large\",\"component\":\"Damage"
    "Info\",\"ref\":\"@DMG_MI@\",\"offset\":20,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:20\"},{\"label\":\"Armor"
    " penetration: extreme angle\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.ap_extreme\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":24,\"type\":\"u32\",\"min\":null,\"max\":n"
    "ull,\"unit\":\"AP\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:24\"},{\"label\":\"Demolition\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\""
    ",\"key\":\"damage.demolition\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":28,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\""
    ":\"mod|DamageInfo:@DMG_MI@:28\"},{\"label\":\"Stagger\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.stagger\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":32,\"type\":\"u32\","
    "\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:32\"},{\"label\":\"Push force\",\"cat\":\"mod:giblett.scope-of-authority\",\"t"
    "arget\":\"P-44 Mist\",\"key\":\"damage.push_force\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":36,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"sh"
    "ared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:36\"},{\"label\":\"Status 1 strength\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.status_1_strength\",\"component\":\"DamageInfo\",\"ref"
    "\":\"@DMG_MI@\",\"offset\":48,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:48\",\"slot\":1,\"slots\":\"damage."
    "\"},{\"label\":\"Status 2 strength\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.status_2_strength\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":56,\"type\":\"f32\",\"min\":0,"
    "\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:56\",\"slot\":2,\"slots\":\"damage.\"},{\"label\":\"Status 3 strength\",\"cat\":\"mod:gib"
    "lett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"damage.status_3_strength\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":64,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"ve"
    "rified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|DamageInfo:@DMG_MI@:64\",\"slot\":3,\"slots\":\"damage.\"},{\"label\":\"Status 4 strength\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\","
    "\"key\":\"damage.status_4_strength\",\"component\":\"DamageInfo\",\"ref\":\"@DMG_MI@\",\"offset\":72,\"type\":\"f32\",\"min\":0,\"max\":1000,\"unit\":\"\\u00d7\",\"applies\":\"now\",\"verified\":false,\"unverified\":true,\"shared\":false"
    ",\"link\":\"mod|DamageInfo:@DMG_MI@:72\",\"slot\":4,\"slots\":\"damage.\"}]}]},{\"title\":\"Handling / Fire\",\"key\":\"c|fire\",\"flat\":false,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Handling\",\"key\":\"c|fire|Handli"
    "ng\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Ergonomics\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.ergonomics\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC"
    "442CC26A90\",\"offset\":356,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:356\""
    "},{\"label\":\"Sway multiplier\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.sway\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":104,\"type\":\"f32\","
    "\"min\":null,\"max\":null,\"unit\":\"\\u00d7\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:104\"},{\"label\":\"Horizontal spread\",\"ca"
    "t\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.horizontal_spread\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":84,\"type\":\"f32\",\"min\":null,\"max\":nul"
    "l,\"unit\":\"mrad\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:84\"},{\"label\":\"Vertical spread\",\"cat\":\"mod:giblett.scope-of-"
    "authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.vertical_spread\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":88,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"mrad\",\"applies\":\""
    "respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:88\"},{\"label\":\"Drift horizontal recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\""
    ":\"P-44 Mist\",\"key\":\"weapon.recoil_drift_horizontal\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":0,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\""
    ",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:0\"},{\"label\":\"Drift vertical recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist"
    "\",\"key\":\"weapon.recoil_drift_vertical\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":4,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":t"
    "rue,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:4\"},{\"label\":\"Climb horizontal recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"we"
    "apon.recoil_climb_horizontal\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":28,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unv"
    "erified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:28\"},{\"label\":\"Climb vertical recoil\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.reco"
    "il_climb_vertical\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":32,\"type\":\"f32\",\"min\":null,\"max\":null,\"unit\":\"\\u00b0/s\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":tr"
    "ue,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:32\"},{\"label\":\"Third-person reticle\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.third_person_ret"
    "icle\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":400,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,"
    "\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:400\",\"values\":[{\"value\":3,\"label\":\"No reticle (3): APW-1 Anti-Materiel Rifle\"},{\"value\":4,\"label\":\"Assault rifle (4): StA-52 Assault Rifle, AR-11"
    " Arbitrator +55 more\"},{\"value\":5,\"label\":\"Style 5 (5): MA5C Assault Rifle\"},{\"value\":6,\"label\":\"Pump shotgun (6): SG-88 Break-Action Shotgun\"},{\"value\":8,\"label\":\"Pistol (8): P-11 Stim Pistol, P-34 B"
    "reacher +1 more\"},{\"value\":9,\"label\":\"Revolver (9): LAS-13 Trident, LAS-17 Double-Edge Sickle +2 more\"},{\"value\":10,\"label\":\"Laser (10): LAS-12 Sai, LAS-16 Sickle +3 more\"},{\"value\":12,\"label\":\"Laser "
    "pulse cannon (12): LAS-99 Quasar Cannon\"},{\"value\":14,\"label\":\"Style 14 (14): 40-K Meltagun, PLAS-45 Epoch\"},{\"value\":15,\"label\":\"Railgun (15): RS-422 Railgun, PLAS-101 Purifier +3 more\"},{\"value\":16,"
    "\"label\":\"Javelin (16): P-33 Missile Pistol, P-92 Warrant +2 more\"},{\"value\":17,\"label\":\"Throwable (17): CQC-19 Stun Lance, CQC-2 Saber +8 more\"}]}]},{\"title\":\"Fire\",\"key\":\"c|fire|Fire\",\"fold\":false,\"p"
    "refix\":null,\"rows\":[{\"label\":\"Suppressed\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.suppressed\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset"
    "\":112,\"type\":\"u8\",\"min\":0,\"max\":1,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:112\",\"values\":[{\"value\":0,\"lab"
    "el\":\"No\"},{\"value\":1,\"label\":\"Yes\"}]},{\"label\":\"Stationary while firing\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.stationary_while_firing\",\"component\":\"WeaponDataCompo"
    "nentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":387,\"type\":\"u8\",\"min\":0,\"max\":1,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027"
    "DEC442CC26A90:387\",\"values\":[{\"value\":0,\"label\":\"No\"},{\"value\":1,\"label\":\"Yes\"}]}]},{\"title\":\"Fire mode\",\"key\":\"c|fire|Fire mode\",\"fold\":false,\"prefix\":null,\"rows\":[{\"label\":\"Fire mode 1 (default)\",\"c"
    "at\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"fire_mode.modes.1\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":144,\"type\":\"u32\",\"min\":null,\"max\":null,\"un"
    "it\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:144\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Autom"
    "atic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Fire mode 2\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"fire_mode.modes.2\",\"component\":\"WeaponDataCo"
    "mponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":148,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponent"
    "Data:0x027DEC442CC26A90:148\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Fire mode 3\",\"cat\":\"mod:giblett.s"
    "cope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"fire_mode.modes.3\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":152,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\""
    ":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:152\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":1,\"label\":\"Automatic\"},{\"value\":2,"
    "\"label\":\"Single\"},{\"value\":3,\"label\":\"Burst\"}]},{\"label\":\"Burst rounds\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"fire_mode.burst_rounds\",\"component\":\"WeaponDataComponentData\""
    ",\"ref\":\"0x027DEC442CC26A90\",\"offset\":140,\"type\":\"u32\",\"min\":1,\"max\":10,\"unit\":\"rnd\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442"
    "CC26A90:140\"},{\"label\":\"Rate of fire X\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"fire_rate.modes.x\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"of"
    "fset\":4,\"type\":\"f32\",\"min\":0,\"max\":3000,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileWeaponComponentData:0x027DEC442CC26A90:4\"},{\"label\":\"Rat"
    "e of fire Y\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.fire_rate\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":8,\"type\":\"f32\",\"min\":n"
    "ull,\"max\":null,\"unit\":\"rpm\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileWeaponComponentData:0x027DEC442CC26A90:8\"},{\"label\":\"Rate of fire Z\",\"cat\":\"mod:g"
    "iblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"fire_rate.modes.z\",\"component\":\"ProjectileWeaponComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":12,\"type\":\"f32\",\"min\":0,\"max\":3000,\"unit\":\"rpm"
    "\",\"applies\":\"respawn\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|ProjectileWeaponComponentData:0x027DEC442CC26A90:12\"},{\"label\":\"Left weapon function\",\"cat\":\"mod:giblett.scope-of-aut"
    "hority\",\"target\":\"P-44 Mist\",\"key\":\"weapon_function.left\",\"component\":\"WeaponDataComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":184,\"type\":\"u32\",\"min\":null,\"max\":null,\"unit\":null,\"applies\":\"respaw"
    "n\",\"verified\":true,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponDataComponentData:0x027DEC442CC26A90:184\",\"values\":[{\"value\":0,\"label\":\"None\"},{\"value\":2,\"label\":\"Rate of fire\"},{\"value\":8,\"labe"
    "l\":\"Programmable ammo\"}]}]}]},{\"title\":\"Ammunition\",\"key\":\"c|ammo\",\"flat\":true,\"plain\":false,\"prefix\":null,\"subs\":[{\"title\":\"Ammunition\",\"key\":\"c|ammo|Ammunition\",\"fold\":false,\"prefix\":null,\"rows\":[{\""
    "label\":\"Capacity\",\"cat\":\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"weapon.capacity\",\"component\":\"WeaponMagazineComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":136,\"type\":\"u32\",\"mi"
    "n\":null,\"max\":2047,\"unit\":\"rnd\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x027DEC442CC26A90:136\"},{\"label\":\"Spare magazines\",\"cat\":"
    "\"mod:giblett.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"magazine.spare_magazines\",\"component\":\"WeaponMagazineComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":148,\"type\":\"u32\",\"min\":null,\"max\":3"
    "1,\"unit\":\"mag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x027DEC442CC26A90:148\"},{\"label\":\"Starting magazines\",\"cat\":\"mod:giblett.s"
    "cope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"magazine.starting_magazines\",\"component\":\"WeaponMagazineComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":140,\"type\":\"u32\",\"min\":null,\"max\":31,\"unit\":\"m"
    "ag\",\"applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x027DEC442CC26A90:140\"},{\"label\":\"Magazines from supply\",\"cat\":\"mod:giblett.scope-of-"
    "authority\",\"target\":\"P-44 Mist\",\"key\":\"magazine.magazines_from_supply\",\"component\":\"WeaponMagazineComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":144,\"type\":\"u32\",\"min\":null,\"max\":31,\"unit\":\"mag\",\""
    "applies\":\"respawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponMagazineComponentData:0x027DEC442CC26A90:144\"},{\"label\":\"Reload duration override (0 = native)\",\"cat\":\"mod:giblet"
    "t.scope-of-authority\",\"target\":\"P-44 Mist\",\"key\":\"reload.duration\",\"component\":\"WeaponReloadComponentData\",\"ref\":\"0x027DEC442CC26A90\",\"offset\":56,\"type\":\"f32\",\"min\":0,\"max\":120,\"unit\":\"s\",\"applies\":\"r"
    "espawn\",\"verified\":false,\"unverified\":true,\"shared\":false,\"link\":\"mod|WeaponReloadComponentData:0x027DEC442CC26A90:56\"}]}]}]}";

static const unsigned char kEdIcons[11302] = {
    0,15,82,45,52,48,32,83,105,103,104,116,108,105,110,101,114,128,0,29,0,1,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,149,254,16,0,10,0,0,0,
    0,0,0,0,0,7,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,36,72,61,71,79,50,87,
    254,252,132,101,106,112,120,113,127,127,69,33,77,100,126,164,160,159,164,187,190,188,63,0,
    2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,
    0,124,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,246,243,255,255,255,255,
    255,255,255,255,255,255,70,0,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,3,0,143,250,248,251,251,252,252,255,253,250,250,250,250,250,251,
    252,251,254,254,250,251,251,250,250,250,251,252,250,252,56,0,3,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,0,139,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,64,0,
    2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,
    0,88,189,160,201,188,179,241,254,227,199,199,198,199,198,231,254,234,148,132,168,212,232,247,
    246,246,246,246,244,248,73,0,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,64,255,67,0,0,0,0,0,105,
    255,24,0,0,0,3,23,40,39,39,39,39,38,41,9,0,1,0,0,0,0,0,0,0,
    0,0,0,1,1,2,2,2,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,
    1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,2,3,0,1,1,100,
    255,184,146,151,150,151,146,198,255,95,3,0,0,3,0,0,0,0,0,0,0,0,0,1,
    1,1,1,1,1,1,1,1,1,1,2,0,0,0,0,0,0,0,0,0,4,0,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,3,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,
    0,2,6,3,70,219,194,248,255,255,255,255,255,255,255,255,255,252,197,187,48,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,18,89,180,178,153,
    130,129,117,142,105,10,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,9,45,45,51,45,53,47,51,48,42,7,0,1,
    1,1,1,2,2,3,4,3,2,2,2,3,4,3,2,3,2,0,0,0,0,0,0,0,
    0,0,0,0,0,0,2,0,14,0,0,0,49,161,255,255,254,253,251,251,251,251,251,253,
    255,254,255,255,238,134,120,106,56,41,27,18,10,14,5,6,6,7,7,7,7,7,7,7,
    9,4,49,211,173,143,150,146,145,155,254,255,216,17,7,8,7,7,7,7,7,7,7,7,
    7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,8,10,113,161,203,252,252,229,252,
    219,243,226,242,252,187,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,3,3,3,3,2,0,1,3,4,4,4,4,4,21,115,135,135,164,170,168,186,248,254,
    255,255,255,255,255,255,255,255,255,255,253,252,255,255,255,255,255,247,232,224,216,219,207,209,
    209,213,213,213,213,213,213,213,214,209,239,255,211,178,181,182,182,186,245,252,247,211,209,209,
    209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,209,208,
    213,255,255,255,255,255,85,228,80,206,106,188,255,255,0,19,4,6,15,119,144,134,84,58,
    37,38,46,66,86,143,172,128,52,0,0,0,0,0,1,0,0,0,0,0,0,0,6,242,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,254,252,252,253,
    253,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,253,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,250,251,253,253,69,217,72,201,96,181,253,239,158,217,
    220,196,72,230,255,255,255,255,246,246,248,255,255,255,255,255,253,160,138,147,140,29,0,0,
    83,134,125,127,127,127,127,173,246,252,251,252,252,253,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,254,254,253,253,253,253,253,253,253,253,253,253,253,253,253,
    253,253,254,255,253,252,252,252,252,253,254,255,238,157,136,139,143,142,142,142,142,142,142,142,
    142,142,142,142,142,142,142,142,142,142,142,142,142,142,142,142,147,232,255,255,255,255,119,236,
    123,223,142,202,255,255,248,255,255,255,250,250,251,251,252,255,255,255,255,255,252,251,253,251,
    255,255,255,255,255,215,186,190,251,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,253,254,213,3,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,
    0,45,70,113,194,202,197,197,197,198,198,193,204,131,245,253,253,253,255,255,255,255,255,254,
    254,254,254,254,255,255,255,255,254,251,251,251,251,255,255,255,255,250,251,251,251,251,251,254,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,250,211,21,3,3,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
    2,2,2,2,2,2,2,2,3,0,0,0,0,0,0,0,0,0,0,0,0,0,253,255,
    255,255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,253,247,254,226,
    240,252,253,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,254,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,252,246,237,187,11,0,1,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,3,3,1,1,0,1,
    1,1,0,1,1,2,238,255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,253,255,255,241,43,90,255,255,254,254,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,252,255,254,254,254,253,253,254,253,254,253,253,
    253,253,254,253,254,253,253,254,254,254,254,254,254,254,254,254,253,254,247,50,17,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,163,255,252,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,252,255,214,107,58,0,18,175,244,255,255,255,255,255,
    255,254,254,253,253,253,255,255,255,255,255,255,255,255,255,255,254,254,235,236,255,253,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,185,10,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,80,255,
    254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,252,255,218,33,0,0,2,
    3,11,40,71,226,254,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    250,255,210,41,175,249,245,237,241,221,221,229,214,240,216,226,224,218,240,213,230,220,222,241,
    238,238,238,238,238,238,238,238,238,220,90,20,1,1,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,41,251,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    252,255,239,37,0,6,2,0,0,3,0,0,176,255,252,252,252,195,175,109,73,91,242,253,
    254,255,255,255,255,255,255,254,255,236,135,0,0,41,39,30,31,13,13,20,7,30,10,17,
    16,11,30,7,21,12,14,30,28,28,28,28,28,28,28,28,31,23,16,2,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,43,246,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,253,255,241,63,0,3,0,0,0,0,1,0,33,211,255,253,255,
    255,183,104,0,0,0,235,255,254,255,255,255,255,255,255,255,123,34,0,2,1,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,49,251,
    255,255,254,254,254,254,255,254,254,254,254,254,254,255,252,253,244,67,0,4,0,0,0,0,
    2,1,34,204,255,253,255,228,96,156,130,65,96,97,184,183,255,254,255,255,255,255,254,255,
    35,0,5,0,0,2,2,2,2,1,1,1,1,2,1,1,1,1,2,1,1,1,1,2,
    2,2,2,2,2,2,2,2,2,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,88,255,255,255,255,255,255,255,253,255,255,255,255,255,255,255,255,255,
    71,0,4,0,0,0,0,0,5,0,168,255,251,251,253,112,0,16,133,95,50,13,58,123,
    254,251,254,254,254,253,251,253,71,2,3,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,156,253,250,253,226,210,210,239,255,242,
    241,241,241,241,240,243,223,93,0,4,0,0,0,0,0,3,0,81,253,250,255,251,255,143,
    10,0,0,0,0,3,0,122,255,255,255,255,255,255,255,255,126,0,2,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,231,255,
    255,255,180,141,136,200,222,40,29,29,28,28,27,30,13,0,2,0,0,0,0,0,2,0,
    17,227,254,254,254,254,214,67,7,1,3,3,2,3,2,113,248,243,241,241,234,225,210,207,
    134,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,135,210,210,142,70,79,79,63,33,0,0,0,0,0,0,0,0,3,
    0,0,0,0,0,1,2,14,165,255,252,255,251,255,129,0,6,0,0,0,0,1,0,50,
    77,69,44,33,16,11,4,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
    2,2,2,2,2,2,1,0,0,0,0,0,0,3,0,81,254,255,252,255,254,250,73,2,
    3,0,0,0,0,0,0,0,4,4,1,0,0,0,0,0,1,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,
    0,2,3,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,17,
    79,214,255,253,255,222,28,0,1,0,0,0,0,0,0,1,0,0,0,0,1,1,1,1,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,4,0,19,160,246,255,176,7,1,1,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,9,80,45,52,52,32,77,105,115,
    116,128,0,59,0,1,0,66,255,219,67,1,4,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,17,177,182,119,5,2,0,0,1,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,29,117,
    53,0,1,0,0,0,0,0,0,0,0,0,0,0,38,255,251,219,96,12,0,1,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,3,2,28,255,242,
    255,154,35,14,3,0,2,2,2,2,2,1,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,3,8,98,255,180,23,0,2,0,0,0,0,0,0,0,0,0,0,124,247,
    253,215,90,15,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,
    6,6,0,0,0,8,254,243,243,255,233,152,142,27,0,0,0,0,0,2,6,5,6,6,
    4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,3,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,2,1,17,229,250,225,56,0,3,0,0,0,0,
    0,0,0,0,0,0,199,249,255,174,34,15,0,1,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,1,0,0,0,6,20,25,95,255,248,251,247,249,255,255,147,25,24,
    25,24,26,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    6,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,8,0,136,255,248,
    221,53,0,4,0,0,0,0,0,0,0,0,0,0,236,255,255,128,0,5,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,14,117,135,166,181,192,252,255,255,
    255,255,255,251,250,241,193,192,193,192,192,153,133,138,134,128,77,80,79,79,79,79,79,79,
    79,79,79,79,79,78,83,41,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,100,255,249,255,215,49,0,5,0,0,0,0,0,0,0,0,0,0,239,254,
    255,130,2,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,27,160,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    233,235,234,234,234,234,234,234,234,234,234,234,234,233,237,208,159,157,157,157,157,157,157,157,
    157,157,157,157,157,157,157,157,157,156,161,163,235,245,254,253,243,73,2,7,1,0,0,0,
    0,0,0,0,0,0,238,254,255,137,0,6,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,2,0,44,218,243,239,242,243,250,254,255,255,255,255,255,255,255,254,251,251,
    251,251,247,241,241,241,241,241,250,249,249,249,249,249,249,249,249,249,249,249,249,250,249,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,249,248,255,248,
    255,87,0,13,5,0,0,0,0,0,0,0,0,0,242,254,255,130,0,6,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,2,0,41,211,254,253,254,254,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,254,254,254,254,254,254,253,253,253,253,253,253,253,253,
    253,253,253,253,253,253,253,252,249,249,249,249,249,249,249,249,249,249,249,249,249,249,249,249,
    249,249,250,250,253,254,255,254,251,235,118,6,2,0,0,0,0,0,0,0,0,0,242,254,
    255,129,0,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,42,214,
    255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,119,88,91,91,91,
    91,91,91,90,88,88,242,254,255,129,0,6,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,2,0,42,214,255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,254,255,255,255,255,255,255,255,255,255,255,253,251,242,254,255,129,0,6,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,2,0,42,214,255,254,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,254,251,250,247,245,245,245,245,245,245,241,249,242,254,
    255,129,0,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,42,214,
    255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,254,255,255,255,252,255,255,
    255,255,255,255,255,236,242,254,255,129,0,6,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,2,0,42,214,255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    254,255,245,187,181,166,124,125,124,124,124,124,129,81,242,254,255,129,0,6,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,2,0,42,215,255,254,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,254,254,237,94,16,17,12,0,0,0,0,0,0,0,0,242,254,
    255,129,0,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,41,208,
    252,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,251,255,178,26,23,0,0,6,6,
    6,6,6,6,6,4,242,254,255,129,0,6,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,8,18,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,39,205,251,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,251,
    255,166,47,12,2,1,0,0,0,0,0,0,0,0,241,254,255,129,1,6,0,0,0,0,
    0,0,0,0,0,0,0,0,5,34,34,98,154,151,105,14,4,5,4,4,4,4,4,4,
    4,4,4,4,4,4,4,4,4,4,4,4,6,5,45,206,251,254,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,254,255,255,255,251,254,162,45,2,0,0,0,0,0,0,0,0,0,0,246,253,
    255,128,0,8,1,1,1,1,1,1,1,1,1,1,1,1,31,38,71,168,255,241,245,221,
    215,215,215,216,216,216,216,216,216,216,215,214,215,216,216,216,216,216,215,214,217,238,239,238,
    248,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,253,255,248,236,172,172,170,170,170,170,
    170,170,170,185,185,185,185,185,186,182,245,255,255,255,253,255,232,91,17,7,2,0,0,0,
    0,0,0,0,0,0,244,248,255,174,5,1,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,160,255,252,255,254,255,255,255,255,255,255,255,255,255,255,255,253,255,251,255,255,255,
    255,255,253,253,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,254,255,255,
    118,58,38,26,0,0,0,0,0,0,0,0,0,0,0,0,0,0,109,236,255,255,254,255,
    248,217,88,0,7,0,0,0,0,0,0,0,0,0,156,255,248,247,121,19,11,11,10,10,
    10,10,10,10,10,10,10,10,12,80,255,249,255,254,255,250,243,210,213,246,243,244,244,244,
    244,245,234,206,237,238,244,244,244,238,236,235,202,218,243,243,254,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,253,253,215,128,40,40,32,24,2,3,2,2,2,2,2,2,2,2,2,2,
    2,3,0,152,255,255,255,255,255,248,255,87,3,1,0,0,0,0,0,0,0,0,48,201,
    255,255,233,173,153,156,154,155,155,156,156,155,156,157,157,156,167,230,253,255,253,254,214,104,
    86,32,38,92,87,88,88,88,88,89,81,36,88,85,89,88,89,85,86,84,28,50,94,180,
    255,251,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,251,255,166,0,35,27,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,1,3,174,255,255,255,255,255,248,242,226,21,0,0,0,
    0,0,0,0,0,0,4,69,144,191,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,253,250,252,251,254,142,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,17,170,237,248,252,253,253,253,253,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,253,255,218,36,
    12,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,110,255,255,255,255,
    255,253,249,255,27,0,0,0,0,0,0,0,0,0,28,33,33,50,81,70,70,76,77,77,
    76,73,73,74,71,70,70,70,191,246,244,248,248,255,154,10,4,3,3,5,5,5,5,5,
    5,5,4,2,5,4,5,5,5,4,4,4,3,2,25,155,255,255,255,255,255,255,255,253,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,254,251,239,39,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,1,0,135,255,255,255,255,255,254,255,217,20,0,0,0,0,0,0,0,0,0,4,7,
    37,11,0,0,0,0,0,0,0,0,0,0,0,0,0,0,105,255,251,255,255,234,130,14,
    0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,25,
    54,94,185,202,198,195,211,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,250,255,112,1,1,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,114,255,255,255,255,255,252,255,130,7,0,0,0,
    0,0,0,0,0,0,0,0,2,2,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
    9,114,183,158,70,23,21,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,12,16,16,14,26,136,233,255,253,255,255,255,255,255,
    255,255,254,255,255,255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,251,254,129,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,11,255,255,255,255,
    255,252,255,113,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,3,1,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,0,0,0,0,0,0,0,
    117,255,248,255,255,255,255,255,255,254,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,252,255,157,7,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,4,14,248,249,255,255,255,252,255,127,7,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,1,1,1,0,5,0,104,255,248,255,255,255,255,255,255,254,234,164,202,255,236,142,
    141,135,170,240,253,254,255,255,255,255,255,255,255,253,255,202,17,0,1,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,255,255,253,255,28,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,1,5,0,139,255,249,255,255,255,255,255,
    253,253,102,0,132,255,71,0,0,0,18,182,255,251,255,255,255,255,255,255,255,254,254,241,
    23,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,
    255,254,254,218,21,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,0,103,
    247,254,254,255,255,255,255,248,255,204,45,4,188,255,17,3,7,1,76,244,252,254,255,255,
    255,255,255,255,255,255,251,255,47,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,4,16,248,249,255,255,255,252,255,110,5,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,1,1,101,245,255,254,255,255,255,255,253,244,247,125,0,0,139,246,14,0,
    2,14,167,255,250,255,255,255,255,255,255,255,255,255,253,254,107,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,255,252,255,108,4,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,1,2,52,246,251,254,255,255,255,255,255,253,248,
    232,83,0,10,35,232,78,1,0,83,253,251,254,252,253,255,255,255,255,255,255,255,254,255,
    170,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,
    255,254,254,201,18,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,213,251,247,
    255,255,255,255,255,255,254,255,255,201,43,0,0,42,26,0,15,202,255,251,255,255,255,255,
    255,255,255,255,255,255,254,255,183,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,4,16,248,249,255,255,255,255,253,255,29,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,1,0,35,127,255,252,254,255,255,255,255,255,255,255,141,62,224,235,163,140,67,56,59,
    97,255,253,255,227,126,164,246,251,255,255,255,255,255,255,255,244,2,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,255,252,255,138,9,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,1,0,39,54,241,254,255,255,255,255,255,255,254,255,237,2,
    0,58,224,254,243,246,251,255,249,250,223,134,38,2,5,221,254,254,255,255,255,255,255,255,
    255,237,68,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,
    255,252,255,108,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,6,43,100,248,255,255,255,
    255,255,255,255,255,254,168,0,4,0,33,81,64,133,158,223,143,49,0,0,0,8,0,225,
    255,254,255,255,255,255,254,255,176,152,65,0,1,0,0,0,0,0,0,0,0,0,0,0,
    0,0,4,16,248,249,255,255,255,252,255,134,8,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
    0,32,42,164,254,255,255,255,255,255,255,254,253,255,49,0,1,0,0,0,0,0,0,0,
    0,0,0,0,1,7,14,207,245,254,255,255,255,255,254,255,197,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,255,255,253,255,29,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,5,0,94,248,254,254,255,255,255,255,255,248,248,223,0,0,
    0,0,1,1,1,2,2,3,2,1,0,0,1,0,34,68,158,255,255,255,255,255,255,255,
    255,6,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,16,248,249,255,255,
    255,254,254,207,19,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,5,14,214,255,252,255,255,255,
    255,255,255,248,249,136,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    125,255,254,255,255,255,255,255,250,45,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,4,16,248,249,255,255,255,252,251,111,5,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
    0,70,234,255,254,255,255,255,255,255,255,247,255,49,0,1,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,1,3,101,254,254,255,255,255,255,255,252,83,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,4,17,246,250,255,255,255,250,255,86,3,1,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,1,0,20,18,154,255,252,255,255,255,255,255,255,252,252,167,2,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,28,255,254,255,255,255,255,255,
    254,139,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,11,253,243,255,254,
    254,250,166,10,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,1,0,14,51,55,204,255,251,255,255,255,255,
    255,255,250,255,50,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    9,225,255,254,255,255,255,255,255,167,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,1,129,253,255,255,255,219,37,0,2,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,15,64,
    177,250,252,255,255,255,255,255,255,253,254,211,22,0,1,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,5,167,255,253,255,255,255,255,255,233,1,1,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,1,0,13,192,255,226,138,41,0,2,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,1,1,13,87,221,255,250,253,255,255,255,255,255,250,255,137,6,2,1,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,120,254,252,255,255,255,255,
    255,252,65,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,23,66,4,
    1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,3,34,48,154,242,252,251,250,254,255,255,
    255,250,255,124,43,28,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,100,255,251,255,255,255,255,255,251,85,0,1,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,39,
    41,82,187,238,255,255,250,251,255,250,255,128,42,26,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,1,0,26,238,251,254,255,255,255,255,255,145,0,3,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,1,5,26,14,0,17,83,161,241,255,255,251,250,255,110,42,30,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,20,204,255,253,255,255,255,
    255,255,174,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,5,9,3,0,0,23,117,143,185,
    255,243,242,193,42,13,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,11,165,255,252,255,255,255,254,255,232,3,2,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,1,4,40,40,34,66,172,242,255,243,28,0,1,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,1,131,254,251,255,255,255,254,255,237,58,0,2,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,2,25,41,36,15,51,64,38,3,1,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,1,83,255,248,255,255,255,
    254,255,243,78,0,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,6,16,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    2,0,34,223,254,253,255,255,255,255,253,126,0,4,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,1,1,2,3,2,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,2,0,32,212,255,253,255,255,255,254,255,184,3,17,3,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,7,150,255,250,255,255,
    255,253,255,204,3,18,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    1,0,8,158,255,250,255,255,255,253,255,199,0,28,3,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,1,1,5,124,254,251,255,255,255,253,255,215,30,21,5,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,0,69,255,252,254,255,
    255,255,254,254,124,0,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,3,0,58,230,253,251,252,253,253,252,250,190,45,3,2,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,2,0,33,209,255,255,255,255,255,255,255,240,91,0,5,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,4,92,209,236,186,163,
    178,180,176,114,45,21,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,1,1,35,51,19,12,6,51,58,58,38,0,3,2,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
};
