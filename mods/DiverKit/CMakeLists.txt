# DiverKit as a CMake project (docs/modding.md): open this folder in Rider, CLion or VS Code, or build it with
#   cmake --preset default && cmake --build --preset default
# (or, without CMake: HellForge.Cli build-mod --mod <this folder>, or BUILD on the launcher's Mods page).
cmake_minimum_required(VERSION 3.25)
project(diverkit C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

file(GLOB DIVERKIT_SOURCES CONFIGURE_DEPENDS src/*.c)
hellforge_add_mod(diverkit ${DIVERKIT_SOURCES})
