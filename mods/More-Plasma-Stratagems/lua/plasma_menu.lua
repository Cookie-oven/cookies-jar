-- HD2-Addon: mods/hade/more_plasma_stratagems_menu
-- Register with the same API as Smarter Guard Dogs; never replace menu widgets.
-- Bingus Shared Loader starts this addon. The DLL alone handles all combat stats.
if rawget(_G, 'MorePlasmaStratagemsMenu') then return end
local state = { build = '2.2.8', status = 'waiting for shared ModOptionsMenu and native DLL' }
rawset(_G, 'MorePlasmaStratagemsMenu', state)
local ffi = require('ffi')
-- Separate declarations: a pre-existing declaration must not prevent later ones.
for _, declaration in ipairs({
    'void* MpsGetModuleHandleA(const char*) __asm__("GetModuleHandleA");',
    'int plasma_mortar_menu_get(unsigned int version);',
    'int plasma_mortar_menu_set(unsigned int version, unsigned int choice);'
}) do pcall(ffi.cdef, declaration) end
state.diagnostics = {}
local function report(key, message)
    if state.diagnostics[key] == message then return end
    state.diagnostics[key] = message
    if type(print) == 'function' then pcall(print, '[More Plasma Stratagems Menu] ' .. key .. ': ' .. message) end
end
report('addon', state.build .. ' loaded')
local kernel = ffi.load('kernel32')
local DLL, VERSION = 'plasma_stratagems.dll', 1
local ID = 'hade.more_plasma_stratagems.mortar_charge'
local bridge, menu_instance, barrage_menu_instance
local BARRAGE_ID = 'hade.more_plasma_stratagems.barrage_preference'
local function apply(value)
    if value ~= 1 and value ~= 2 then return false end
    local ok, accepted = pcall(bridge.plasma_mortar_menu_set, VERSION, value)
    state.status = ok and accepted == 1 and 'active' or 'native bridge refused choice'
    return ok and accepted == 1
end
local function register_barrage(menu)
    if menu == barrage_menu_instance then return end
    -- Native detection checks the loaded mod ID and its actual barrage row.
    -- A missing symbol (older DLL) or return 0 leaves this option absent.
    local ok, current = pcall(function() return bridge.plasma_barrage_menu_get(VERSION) end)
    if not ok or (current ~= 1 and current ~= 2) then report('barrage', not ok and tostring(current) or 'waiting for compatible Beel barrage'); return end
    local spec = {
        type = 'choice', mod = 'More Plasma Stratagems', label = 'Plasma Barrage Grouping',
        choices = { "Beelzebub's", 'More Plasma Stratagems' }, default = current,
        description = 'Choose where Orbital Plasma Barrage is grouped: with Beelzebub\'s Strat Pack (default), or with More Plasma Stratagems in the normal offensive sorting. The separate Pulse Barrage is unaffected. Change before a mission, reopen selection and reselect the barrage.'
    }
    local added, accepted, why = pcall(menu.register_option, BARRAGE_ID, spec)
    if not added or not accepted then report(spec.label, 'shared menu rejected registration: ' .. tostring(added and why or accepted)); return end
    local function apply_barrage(value)
        if value ~= 1 and value ~= 2 then return false end
        local changed, result = pcall(function() return bridge.plasma_barrage_menu_set(VERSION, value) end)
        return changed and result == 1
    end
    local hooked, subscribed = pcall(menu.on_change, BARRAGE_ID, apply_barrage)
    if not hooked or subscribed == false then report(spec.label, 'callback registration failed: ' .. tostring(subscribed)); return end
    local got, saved = pcall(menu.get, BARRAGE_ID)
    if got and (saved == 1 or saved == 2) then apply_barrage(saved) end
    barrage_menu_instance = menu
    report('barrage', 'registered')
end

local function register()
    local menu = rawget(_G, 'ModOptionsMenu')
    if type(menu) ~= 'table' or menu.api ~= 1 or type(menu.register_option) ~= 'function'
       or type(menu.get) ~= 'function' or type(menu.on_change) ~= 'function' then return end
    if not bridge then
        if kernel.MpsGetModuleHandleA(DLL) == nil then return end
        local ok, lib = pcall(ffi.load, DLL)
        if not ok then state.status = 'waiting for native DLL'; return end
        local available, value = pcall(function() return lib.plasma_mortar_menu_get(VERSION) end)
        if not available or (value ~= 1 and value ~= 2) then return end
        -- Use only the two known-working exports for every control. This also
        -- avoids silently treating newer export lookup failures as old DLLs.
        local get, set = lib.plasma_mortar_menu_get, lib.plasma_mortar_menu_set
        bridge = {
            plasma_mortar_menu_get = get, plasma_mortar_menu_set = set,
            plasma_balance_menu_get = function(v) return v == 1 and get(0x10001) or 0 end,
            plasma_balance_menu_set = function(v,c) return v == 1 and set(0x10001,c) or 0 end,
            plasma_barrage_menu_get = function(v) return v == 1 and get(0x10002) or 0 end,
            plasma_barrage_menu_set = function(v,c) return v == 1 and set(0x10002,c) or 0 end
        }
        state.lib = lib -- keep the module reference alive
    end
    local native_ok, native_active = pcall(state.lib.plasma_mortar_menu_get, 0x10003)
    if native_ok and native_active == 1 then
        state.status = 'registered through native MODS menu API'
        report('native', state.status)
        return
    end
    register_barrage(menu)
    if menu == menu_instance then return end
    local current = bridge.plasma_mortar_menu_get(VERSION)
    local spec = {
        type = 'choice', mod = 'More Plasma Stratagems', label = 'Plasma Mortar Charge',
        choices = { 'Max Charge', 'Overcharge' }, default = current,
        description = 'Max Charge: Heavy Armor penetration (AP4), 400/200 direct-hit and 500/500 explosion damage, 2.3/3/4 m blast radii. Overcharge: Anti-Tank 1 (AP5), 400/200 direct-hit and 800/800 explosion damage, 3/4/5 m blast radii. Changes only the Plasma Mortar. Shell flight, ammunition, fire rate and cooldown stay the same. Redeploy the mortar after changing this option.'
    }
    local ok, added, why = pcall(menu.register_option, ID, spec)
    if not ok or not added then state.status = 'registration failed: ' .. tostring(ok and why or added); return end
    local hooked, subscribed = pcall(menu.on_change, ID, apply)
    if not hooked or subscribed == false then state.status = 'callback registration failed'; return end
    local got, saved = pcall(menu.get, ID)
    if got and (saved == 1 or saved == 2) then apply(saved) end
    menu_instance = menu
    report('mortar', 'registered')
    state.status = 'registered in shared MODS tab'
end
-- Retry after late menu/DLL startup, and after a shared-menu instance is replaced.
-- Registration is never repeated for the same instance. No polling of game stats.
local previous = rawget(_G, 'update')
local frames = 0
local function step(...)
    frames = frames + 1
    if frames % 60 == 0 then
        local ok, err = pcall(register)
        if not ok then state.status = 'registration error: ' .. tostring(err); report('registration', tostring(err)) end
    end
    if type(previous) == 'function' then return previous(...) end
end
local boot_ok, boot_error = pcall(register)
if not boot_ok then report('registration', tostring(boot_error)) end
rawset(_G, 'update', step)
