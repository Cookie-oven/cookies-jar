# Shared Callback Manager Client SDK 0.2.0

Initial 0.1.0 provider release documentation. This is a portable authoring library, not an installable mod. The header, example and code version are unchanged. The provider is supplied separately; do not embed it in a consumer. Players install complete provider and consumer packages through HellForge's normal Mods workflow.

The canonical header and complete example retain their historical development comments to preserve frozen source identity. This document states the current version and verification status.

## Startup behavior

Call `hfd_startup_begin` from `hellforge_mod_init`, before your mod installs concurrent callbacks or hooks. The SDK checks the complete startup roster using the canonical provider ID `local.hf-shared-dispatcher`.

| Startup roster | Result |
|---|---|
| Provider absent from a complete, valid roster | Register one DIRECT callback during initialization. That choice stays fixed. |
| Provider present, including an entry with `loaded == 0` | Reserve no direct callback. Wait for `HF_EVENT_GAME_LOADED`, then attempt SHARED admission with bounded recovery. |
| Missing or inconsistent metadata, a conflicting entry, or uncertain admission | Keep business work inactive. |

A listed provider that fails to load or remains unusable through the recovery window leaves this mod INACTIVE. Fix the provider and restart the session. It does not register a late direct fallback. This accepted policy does not recover every provider failure.

When the provider is absent, DIRECT registration is attempted once during initialization. Refusal leaves this mod INACTIVE; an uncertain result stays quarantined. Neither result is retried later, so startup recovery does not cover failed DIRECT registration.

The ready-provider path creates no timer. If retry is needed, the SDK uses a bounded, one-shot Windows process-pool timer. Its worker performs provider discovery and provider control calls only. It makes no HellForge raw-registration or logging calls. Discovery does not run in the frame callback. Worker qualification covers the original Shared Callback Manager 0.1.0 control implementation; matching an ABI alone does not establish that another provider implementation avoids HellForge logging or other unsafe worker calls.

There is no standby raw callback, live DIRECT-to-SHARED migration, or raw-slot reclamation. A committed DIRECT route stays DIRECT until the session ends.

## Authoring contract

Keep one zero-initialized static `HfdStartup` per fallback-capable mod. Combine that mod's frame work in its one business callback. Do not also register the same work with `hf->on_game_thread`, and do not operate on the startup object's embedded legacy adapter.

Use these starting limits:

```c
HfdRecoveryLimits limits = {8, 0, 8, 2000, 3000};
/* shared attempts, raw attempts, activation attempts,
   shared recovery window in milliseconds, total window in milliseconds */
/* Pass 250 as the timer interval in milliseconds. */
```

Initialize the business context before beginning startup. `hfd_startup_begin` may call a load-event handler synchronously when that event has already fired. An `HFD_OK` result can mean that startup is armed; it does not prove provider admission, readiness or a first business callback.

Call `hfd_startup_ready` only after business initialization is complete. Both `HFD_OK` and `HFD_PENDING` accept the readiness request. PENDING preserves automatic recovery while the event or provider is awaited; do not cancel it as an error. Readiness opens business delivery only after admission. Adapt your existing entry point using the complete [example](examples/minimal_mod.c); do not compile both entry points into the same mod. The example stays loaded but inactive when setup fails.

Cancel with `hfd_startup_cancel`. Only `HFD_DRAINED` permits releasing the business context. `HFD_PENDING`, `HFD_BUSY` and uncertainty require retaining it and following the cancellation result; they do not authorize another route. Keep the `HfdStartup` object, its callback code and other SDK storage resident for the entire session, including after DRAINED. Already queued timer callbacks can still inspect that inactive storage.

## One implementation translation unit

In exactly one C or C++ translation unit:

```c
#define HF_DISPATCHER_CLIENT_IMPLEMENTATION
#include "hf_dispatcher_client.h"
```

Include the header normally everywhere else. The implementation macro enables all four client layers in the correct order. Declarations use C linkage for C++ callers. The header requires Windows x64, HellForge SDK 15 and Windows Vista-or-later threadpool declarations.

The original `HfdAdapter` API remains available. Its first route selection belongs in `hellforge_mod_init`; its shared-only retry behavior does not provide the new automatic startup policy. Use `HfdStartup` for new integrations.

## Status and thread observations

Read the public snapshot with `hfd_startup_get_status(&startup, &status)`, setting `HfdStartupStatus.size` to `sizeof status` first. It reports phase, route, reason, roster decision, readiness and attempt counters. Thread fields include `initial_control_thread`, `timer_callbacks`, `timer_thread_count`, `timer_thread_overflow` and `timer_threads[16]`. Fields are sampled individually; they are not one globally consistent instant.

Inspect status from your own suitable control path; the SDK does not log from a timer worker. Callback and worker IDs are observed numeric IDs. They do not measure OS thread creation, total process threads or exclusive ownership. A process-pool timer may add or retain worker threads even after it is closed.

Keep initial/control, timer and business observations separate. To compare several mods, deduplicate IDs into one global union. Do not add each mod's count, because mods may share a thread. A full table with overflow means the remaining observations are unknown; it does not mean zero. Mods without observations remain UNOBSERVED. These samples do not establish performance or sandbox behavior.

## Qualification and distribution

The unchanged canonical header passed owned offline Windows C11/C++17 policy, readiness, timer, lifetime and complete-example controls. Integrated consumers using this SDK also have bounded SHARED/DIRECT game observations with the original 994d provider. Those observations do not exercise every recovery, timeout, failure or arbitrary-consumer lifetime path. The exact 6ba2 provider supplied with this release retains its 48 offline cases. Its in-game check on 2026-11-04 loaded the same DLL, delivered shared callback milestones 1 and 120 to eight integrated consumers, and ended with natural exit code 0, an empty game job and a stopped backend. See the provider TESTING.md. No Linux, sandbox, maximum 64-client, OS-thread, performance or every-mod qualification is claimed.

Reviewed target: Windows x64, HellForge 0.3.0-beta, engine 0.1.41, SDK 15, game build 25480438, commit 4a5373b88b8d001b58927edc27aa1b998578fe9f. Follow that version's official runtime/packaging contract. Complete original MIT source is supplied; official HellForge headers and toolchains remain external developer inputs. BUILDING.md is developer-only. Players do not compile, run installation scripts or change Windows security settings.

AI disclosure: AI-assisted tools were used during the development and documentation of this mod.
