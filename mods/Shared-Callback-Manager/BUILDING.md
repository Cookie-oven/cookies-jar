# Developer-only build

This is a reproducibility procedure, not an end-user installation workflow. The ZIP includes a prebuilt DLL and users do not compile it.

Use the existing pinned Windows x64 Zig0.17.0 compiler (SHA256 f54b14f02a4d7d8ac62a94a0663486eb166bba3745d85b466238c1b93e723d46) and HellForge SDK15 (hellforge_mod.h SHA256 ce790f4bd6c820f127f39686d8c94ee0223452bb341783e3136f56f2dd9f73c1). Do not install or download tools as part of a mod install. The build uses only Kernel32 Windows APIs and freestanding C support supplied in src/support.c.

From this source root, use the existing compiler with these arguments, substituting the actual existing tool/SDK locations:

```
zig cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -g0 -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -fsanitize=undefined -fsanitize-trap=undefined -isystem <zig>/lib/libc/include/any-windows-any -I<hellforge>/app/sdk -Iinclude -lkernel32 -shared -Wl,--entry,DllMain src/provider.c src/support.c -o hf_shared_dispatcher.dll
```

Set ZIG_GLOBAL_CACHE_DIR, ZIG_LOCAL_CACHE_DIR, TEMP and TMP to bounded, owned developer scratch before the command. Run attached and retain exit status/log. These build flags match the tested configuration, with undefined-behavior traps and no external sanitizer runtime; they do not guarantee memory safety. Byte-identical reproduction across different tool/SDK inputs is not promised.

The manifest deliberately sets prebuilt=true, sdk15 and game25480438. This selects the included DLL even though corresponding sources are supplied. Package with the installed official HellForge package-mod workflow using an explicitly owned output folder; never copy the SDK, HellForge components or tools into the ZIP. No test host, synthetic fixture, local record, log or private identity belongs in the production package.
