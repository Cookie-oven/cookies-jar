# Developer build notes

This SDK is source for mod authors. Players install complete mod ZIPs through HellForge's Mods workflow and do not run the commands below.

The SDK targets Windows x64, HellForge 0.3.0-beta, engine 0.1.41, SDK 15, game build 25480438 and commit `4a5373b88b8d001b58927edc27aa1b998578fe9f`. Use the matching official [SDK and modding instructions](https://github.com/SkyeShade/HellForge/blob/4a5373b88b8d001b58927edc27aa1b998578fe9f/docs/modding/README.md). The [runtime guide](https://github.com/SkyeShade/HellForge/blob/4a5373b88b8d001b58927edc27aa1b998578fe9f/docs/modding/runtime.md) places registration in `hellforge_mod_init`.

Copy the generated `hf_dispatcher_client.h` beside your project's sources. Keep HellForge's `hellforge_mod.h` external. Define `HF_DISPATCHER_CLIENT_IMPLEMENTATION` in exactly one translation unit and include the header normally in the others. No provider import library or provider implementation is included. The public provider ABI remains 1.0.

The following are developer-only example arguments, using an existing compatible Zig compiler and SDK. Substitute your own tool and SDK locations:

```text
zig cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -g0 -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -fsanitize=undefined -fsanitize-trap=undefined -isystem <zig>/lib/libc/include/any-windows-any -I<hellforge-sdk> -I. -lkernel32 -shared -Wl,--entry,DllMain examples/minimal_mod.c -o example.dll
```

For C++17, replace `-std=c11` with `-std=c++17 -fno-exceptions -fno-rtti -x c++`. The example gives its exports C linkage. The header sets `_WIN32_WINNT` to at least `0x0600` before Windows declarations and rejects an explicitly lower target.

The exact SDK header and example passed these Windows C11/C++17 configurations, including complete example DLL builds without private test-support code. Declaration-only second translation units, exports, native loading and deferred-startup behavior also passed owned controls. The fixtures explicitly adapt HellForge boundaries. These checks do not prove an installable example package, game behavior or sandbox compatibility. Keep compiler output and exit status for review.

Use your normal supported HellForge source-mod or prebuilt-mod packaging workflow for the finished consumer. An isolated example DLL is not a complete mod package. Keep its own source available and ship its own files only. The provider stays in its separate complete package.

Release preparation must bind the final header, explanation, example, version, license and qualification evidence to exact bytes. Source generation refuses existing output and keeps immutable source snapshots and a transform manifest. Do not replace an accepted SDK or provider artifact with this release build before its review and acceptance are complete.
