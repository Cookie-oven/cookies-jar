# Scope of Authority backport (its weapons, armour and cosmetics, and the SS-500 Pale Prosecutor) as a CMake project. HellForge builds it by itself before each session.
cmake_minimum_required(VERSION 3.25)
project(scope_of_authority C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(scope_of_authority src/scope_of_authority.c src/amw20_apex.c
    src/las44_nova.c src/g11_caltrops.c src/r40_sightliner.c src/p44_mist.c src/mist_route.c src/sl_route.c src/sl_mags.c src/soa_crash.c src/soa_editor.c src/ap_label.c src/cos.c src/soa_menu.c src/apex_kd.c src/soa_tick.c src/soa_owner.c src/tm_tick.c src/sl_saved.c src/soa_defer.c src/soa_video.c src/soa_cards.c src/soa_showcase.c src/soa_icons.c)
target_link_libraries(scope_of_authority PRIVATE user32 kernel32 psapi)
