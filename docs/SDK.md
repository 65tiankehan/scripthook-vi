# ScriptHook VI SDK: one mod, every platform

This SDK builds a GTA VI story-mode mod from **one source tree** for:

| Target | Output | Runs in | Status |
|---|---|---|---|
| `pc` | `<mod>.asi` (Windows DLL) | ScriptHook VI core (`dinput8.dll` + `shvi/ScriptHookVI.dll`), today under the VIctory-based layer | in game ✅ |
| `sim` | `<mod>.so` / the PC `.asi` | `shvi_sim`, the offline simulator: no game, scripted keys, menu as text | ✅ (CI) |

PS5 mods are built from the same source with the separate
[scripthook-vi-ps5](https://github.com/modpapi/scripthook-vi-ps5) repository, which uses this SDK as a submodule.

Story mode and offline only. Every host stops all mods when it detects an online session.

> This is a research and education project that uses reverse engineering. It shares no proprietary files. See [Purpose and rules](../README.md#purpose-and-rules).

## Quick start (the `shvi` CLI)

```sh
# install (single binary + SDK into ~/.shvi)
curl -fsSL https://github.com/modpapi/shvi/releases/latest/download/install.sh | bash       # Linux / macOS / WSL
irm https://github.com/modpapi/shvi/releases/latest/download/install.ps1 | iex              # Windows PowerShell
# or from a checkout of https://github.com/modpapi/shvi:  bun run cli   (the CLI has its own repository and releases)

shvi doctor                 # what this machine can build, and how to fix the rest
shvi new                    # guided: name, language (C++ / C), template, CI workflow
cd my-mod
shvi build                  # every target in shvi.json   (--target pc|sim)
shvi test                   # build + run the mod in the simulator (ctest)
shvi sim                    # run it in the simulator and print the menu
shvi package                # dist/<id>-<version>-pc.zip
shvi deploy pc --game "D:\Games\GTA VI"
```

`shvi new` without flags asks everything. For scripts: `shvi new --yes --name "My Mod" --lang cpp --template trainer`.

### Templates

| Template | Language | What you get |
|---|---|---|
| `blank` | C or C++ | one script loop that logs every 5 s |
| `menu` | C++ | a menu (F4) with Player, World and Settings pages |
| `trainer` | C++ | a mod-menu trainer: heal, god mode, never wanted, teleport, vehicle repair, lock time; a feature appears only when the running build binds its natives |

### A generated project

```
my-mod/
  shvi.json                    name, id, version, language, template, targets, SDK version
  CMakeLists.txt               include(ShviMod.cmake) + shvi_add_mod(my_mod SOURCES src/main.cpp)
  src/main.cpp                 your mod (src/features.hpp for the trainer)
  .github/workflows/build.yml  simulate (ubuntu) + pc (windows) jobs; zips attached to v* releases
  README.md  .gitignore
```

## What each platform needs

| Target | Host | Tools |
|---|---|---|
| `pc` | Windows | Visual Studio 2022+ with C++ (MSVC x64), CMake ≥ 3.24 (VS ships one) |
| `sim` | Linux / macOS (on Windows the PC build is simulated) | any C++20 compiler, CMake |

## Without the CLI

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_mod LANGUAGES C CXX)
include($ENV{SHVI_SDK}/sdk/cmake/ShviMod.cmake)
enable_testing()
shvi_add_mod(my_mod SOURCES src/main.cpp)   # .asi / .so depending on the platform
```

```sh
cmake -S . -B build/pc -A x64 && cmake --build build/pc --config Release           # pc
cmake -S . -B build/sim && cmake --build build/sim && ctest --test-dir build/sim   # sim
```

`shvi_add_mod(<name> SOURCES ... [INCLUDES ...] [DEFINES ...] [LIBS ...] [SIM_ARGS ...] [NO_INSTALL])`.
On `pc` and `sim` it also builds `shvi_sim`. It adds a `<name>_sim` test (300 frames, opens and walks the menu).

## Writing portable mods

The C ABI (`shvi/shvi.h`) is the same on every platform. Three rules keep a mod portable:

1. **Register with `SHVI_THIS_MODULE`**, never `&__ImageBase`:
   `api->script_register(SHVI_THIS_MODULE, ScriptMain, nullptr)`.
2. **No OS headers in the mod.** For files next to the mod use `shvi/platform.h`:
   `shvi_mod_data_dir(buf, n)` gives `<game>\shvi\` on PC and `/data/shvi/` on PS5. Use `<chrono>` for time.
3. **Gate on availability.** `shvi::native_exists("NAME")` (ABI 1.5) tells you whether the running build binds a
   native. The hook binds natives per game build *and* per platform. A mod that checks runs everywhere and offers
   what is there. `world_get_all`, `present_register`, `script_function_call` return `SHVI_E_UNSUPPORTED`
   where a platform lacks them.

Input is the same everywhere: keys arrive as Windows virtual-key codes (`shvi::ui::vk`). On PS5 the runtime
maps the pad: **L1 + R3 → F4** (menu), d-pad → arrows, Cross → Return, Circle → Back, Square → Numpad5,
Triangle → Numpad0. `shvi::ui::InputQueue` works unchanged.

Platform macros, if you really need one: `SHVI_PLATFORM_WIN64`, `SHVI_PLATFORM_PS5`, `SHVI_PLATFORM_SIM`,
and the string `SHVI_PLATFORM_NAME`.

## Game HUD text (ABI 1.8)

The game draws these itself, so they look like the game's own UI. They work under hosts where the overlay
does not show.

```cpp
std::uint64_t id = 0;
shvi::hud_help_show("Skip this task?~n~~INPUT_SCRIPT_PAD_DOWN~ Skip", -1, &id);  // help box, top left
shvi::hud_help_clear(id);
shvi::hud_subtitle_show("Hello from a mod", 5000);                               // subtitle line, bottom centre
shvi::hud_subtitle_clear();
```

- Text is UTF-8, at most 511 bytes. It uses the game's markup: `~n~` is a new line, `~INPUT_<NAME>~` is
  a button icon.
  Colours, icons and modifiers such as `|UrgentPulse` are in
  [reference/TEXT_MARKUP.md](reference/TEXT_MARKUP.md).
- A duration of `-1` keeps the text shown until you clear it.
- The subtitle line is the game's objective text. There is one line, and a mission can replace it.
- Call these from a script callback. They return `SHVI_E_UNSUPPORTED` on hosts and builds without support.
  The help box needs build 1794606036 for now.

How it works on the Xbox build: the core calls the game's own code paths and swaps the text in at the
last step.
- **Subtitle:** `UILOG_SET_CACHED_OBJECTIVE` with no text, then `_UILOG_PRINT_CACHED_OBJECTIVE`. A one-shot
  detour on the routine that copies the objective string gives it the mod's text.
- **Help box:** the shared script library `08d17348` builds a type 4 HUD message and posts it with
  `_PLAY_HUD_MESSAGE_04`. A one-shot detour on the native message constructor replaces the text it copied.
  `_CLEAR_MESSAGE_REQUEST(4, id)` removes it.
- Both detours act only on the calling thread, once per call. See `src/games/gta6/vi_hud.h`.

## The simulator

```
shvi_sim <plugin-file|dir> [--frames N] [--frame-ms N] [--key F:KEY]... [--bind NAMES] [--bind-all]
                           [--draw] [--trace] [--block-at F] [--expect TEXT]...
```

It hosts the portable engine with a simulated clock. Natives return zeros. It answers pure natives
exactly (`STRING_HASH`). `--draw` prints the last frame's `UI_DRAW_TEXT` calls, that is, your menu as text.
`--block-at` latches the online guard and checks that the mod stops. The exit status is non-zero if a plugin
fails to load, a script crashes, or an `--expect` text never appears in the log.

## PS5

The PS5 runtime, ELF loader payload, toolchain file and deployment guide live in
[scripthook-vi-ps5](https://github.com/modpapi/scripthook-vi-ps5). A mod that follows the portability rules
above builds there unchanged.

## Owner tick (ABI 1.10)

Some natives act for the script that calls them: creating a camera, `PAUSE_CLOCK`, `DELETE_PED` / `DELETE_VEHICLE`
(they delete only what that script owns, so take the entity with `SET_ENTITY_AS_MISSION_ENTITY` first). The tick
runs after a game script, and not every one of those may own entities. Called from one that may not, these
natives fault or do nothing.

```cpp
if (shvi::script_owner_tick() == SHVI_OK) {
    // this tick follows a script that may own entities: call them now
} else {
    // SHVI_E_NOT_READY: the core will give such a tick soon (1 to 2 s, longer while loading). Ask again next tick
}
```

Hosts without it report `SHVI_OK`. Async creation (`script_function_call` of the ped wrapper) returns
`SHVI_E_NOT_READY` in the same case: call it again on a later tick.

`world_get_all` may leave entries null when the game's script reference pool is nearly full. Skip them.

## Creating a ped (ABI 1.12)

GTA VI has no `CREATE_PED`: the async native returns a Task, which the game holds weakly, needs a script program's
own task type, and works only on an owner tick. `ped_create` does all of it: it waits for an owner tick, runs the
game's ped wrapper, pins the task, waits for it, reads the ped's reference, unpins, and makes the ped visible.

```cpp
shvi_entity_ref ped;
if (shvi::ped_create(key, x, y, z, heading, 0, &ped) == SHVI_OK) { /* ped is a visible, live entity */ }
```

- Call it from a script fiber: it waits with `script_wait` (`SHVI_E_NOT_READY` from a tick or key callback).
- `key` is the full 64-bit model key: the low 64 bits of MurmurHash3 x64_128 (seed 0) of the lowercase model name.
  A 32-bit hash makes the game refuse the request. `heading` is in radians. `timeout_ms` 0 means 10 s.
- `SHVI_E_FAILED` (-6): the game refused it, or it timed out. A task that timed out is left pinned (releasing one
  that still runs corrupts the heap); the log (`shvi.log`, one `ped_create:` line per call) says why.
- `SHVI_E_UNSUPPORTED` in the simulator, on PS5 and on game builds without the wrapper (only 1794606036 has it).
  Check `SHVI_API_HAS(api, ped_create)` before relying on it.

## The game image (ABI 1.13)

`game_image` is ScriptHookV's `getGameBase`: the first byte of the game's executable as the host mapped it, and its
size. Plugins that read game data at known offsets (a build's own globals or tables) start from it.

```cpp
std::size_t size = 0;
auto* base = static_cast<const std::uint8_t*>(shvi::game_image(&size));
if (base && shvi::api()->game_build() == 1794606036u) { /* offsets of Xbox 1.0.2.1 */ }
```

- Offsets belong to one game build. Check `game_build`, or the image's own header, before reading at one.
- `nullptr` (size 0) in the simulator, on platforms whose host does not expose the image (PS5 today), on hosts older
  than ABI 1.13, and once the online guard has latched. Any thread.

## The game's code (ABI 1.14)

For what has no native: find a game function by its bytes, call it on the script thread, or run your code in its
place. These replace a private pattern scanner and a private copy of MinHook in each plugin.

```cpp
// Once, after checking the build (the bytes here are only an example). A pattern survives a game patch more often than an offset does.
std::uint32_t matches = 0;
void* post = shvi::game_find("41 56 56 57 53 48 83 EC ? 48 8B F1 8B FA", &matches);
if (!post) { /* matches == 0: not in this build; 2 or more: the pattern is not unique */ }

// In a script or tick callback: integer and pointer arguments, integer result.
std::uint64_t args[] = {reinterpret_cast<std::uint64_t>(manager), 0xC44A10D7u, reinterpret_cast<std::uint64_t>(&event)};
std::uint64_t result = 0;
int rc = shvi::game_call(post, 0, args, 3, &result);

// A detour. It runs on the game's own threads.
static std::int64_t (*g_original)(void*, std::uint32_t, const std::uint32_t*);
static std::int64_t Detour(void* mgr, std::uint32_t channel, const std::uint32_t* event) {
    g_seen.store(channel);                       // note it; the script acts on it later
    return g_original(mgr, channel, event);
}
shvi::game_hook(post, reinterpret_cast<void*>(&Detour), reinterpret_cast<void**>(&g_original));
```

- **`game_find(pattern, &matches)`**: hex bytes separated by spaces, `?` for any byte; the first and last byte must be
  given. It searches the executable sections of the game and returns the address only when exactly one place matches.
  `matches` is counted up to 8. A scan reads the whole code (tens of milliseconds): do it once. Any thread.
- **`game_call(function, flags, args, argc, &ret)`**: up to `SHVI_CALL_MAX_ARGS` (12) arguments, script and tick
  callbacks only (`SHVI_E_NOT_READY` elsewhere). No float arguments or results. `SHVI_CALL_SCRIPT_HEAP` runs the call
  inside the game's script heap, which functions that create script objects need; `SHVI_E_UNSUPPORTED` on a build whose
  heaps the host does not know. A call that faults returns `SHVI_E_FAILED` instead of ending the game, and the game's
  state is then unknown.
- **`game_hook(target, detour, &original)`**: one hook per target. The detour runs whenever the game calls the
  function, on whichever thread does: keep it short, call no natives and do not wait in it. `game_unhook(target)`
  removes it; `module_unregister` and a plugin reload remove every hook of the plugin.
- In the simulator, `game_hook` returns `SHVI_E_UNSUPPORTED`. On PS5 it works once the PS5 runtime gives the host a
  hook backend, and returns `SHVI_E_UNSUPPORTED` until then. `game_find` finds nothing unless the host exposes a game
  image. `game_call` works on every host.
- All three depend on one game build's code. Check `game_build` first.

### The game's TLS (ABI 1.15)

Game code finds its per-thread state (the running script thread, the current script heap) in its TLS block:
`mov rax, gs:[58h]` then `mov rax, [rax]`. Code you pass to `game_call`, and a `game_hook` detour, that needs that
state takes the block from `game_tls()`, not from `gs:[58h]`:

```cpp
// In a script or tick callback, or in a detour. The offset is one build's (an example only).
auto* tls = static_cast<std::uint8_t*>(shvi::game_tls());
if (tls) { std::uint32_t heap; std::memcpy(&heap, tls + 5208, 4); }
```

- **Under VODKA, VIctory and its forks** (on Windows and under Linux/Proton), `gs:[58h]` is the layer's TLS array,
  not the game's. The layer rewrote each `mov rax, gs:[58h]` in the game's code into `call <thunk>` plus a 4-byte
  nop, and its thunk returns the game's TLS array. `game_tls` calls that thunk. Reading `gs:[58h]` yourself there
  gives the layer's data: zeros at best, a crash at worst. Do not search the game's code for the thunk either.
- On a build where the host found the read untouched, `game_tls` is `gs:[58h]` slot 0.
- Call it on a game thread: a script or tick callback (the game's script thread), or a detour (the thread that
  called the target). On a thread you started, it is not the script thread's block.
- `nullptr` where the host does not know how the build reads its TLS (the simulator, PS5 today, a build whose
  profile did not find the read), on hosts older than ABI 1.15, and once the online guard has latched.

## Native ids and engine hashes (ABI 1.16)

A native has two 64-bit numbers, and `native_init` takes only one of them:

| | Example (PLAYER_PED_ID) | Where you see it |
|---|---|---|
| **Engine hash** | `0x56490000FA92E226` | What `native_init`, `native_exists` and `script_native_task` take: `shvi_engine_hash("NAME")`, `shvi::sdk::EngineHash("NAME")`. The generated wrappers use it. |
| **Handler id** | `0x6471F11FF69D8A77` | The id the native's handler carries in the game's code: `"id"` in `nativedb/db/<build>/native_table_full.json`, the native console and tracer, tables made from the NativeDB. |

Passing a handler id to `native_init` calls nothing, and `native_exists` says 0. The engine hash follows the
native's name, which can change when the NativeDB names a native (an unnamed one is `_0x<id>`); the handler id
does not. A mod that keeps a table of ids maps each one once:

```cpp
std::uint64_t hash = shvi::native_hash_from_id(0x6471F11FF69D8A77ull);  // 0x56490000FA92E226
if (hash && shvi::native_exists(hash)) { /* call it with native_init / invoke */ }
```

- `native_hash_from_id` answers from the native table the player installed for the running build
  (`shvi\natives\<PE timestamp>.json`). It returns 0 for an id that table does not list, when no table is
  installed, on hosts older than ABI 1.16, in the simulator, and on PS5 until its runtime has a native table.
- A non-zero hash is not a promise: a handler that moved in this build is not bound. Ask `native_exists`.
- Any thread. The answer does not change while the game runs: map at load and keep the hash.

## Script points (ABI 1.17)

Script fibers and tick callbacks run once a frame, after the game's scripts ran. Some game work only behaves while
the scripts run: script UI field-changed notices sent from a tick hang the game's UI (the watchdog ends the game
about 30 s later), while the same calls made right after a game script's call to a native work. A script point runs
your callback there.

```cpp
// fn runs right after each call a game script makes to the native, on that script's thread.
static void UiWork(void*) {
    if (!g_dirty.exchange(false)) return;      // nothing to do: return at once
    shvi::game_call(g_notify, 0, args, 1);      // natives and game_call work here
}
shvi::script_point_register(shvi_engine_hash("VI_NOTIFY_SCRIPT_FIELD_CHANGED"), &UiWork);
```

- `native` is an engine hash, as `native_init` takes it. It must be a script native of the running build; anything
  else is `SHVI_E_UNSUPPORTED`. Pick a native the game's scripts call while the state you need holds (a UI native
  for UI work).
- The callback runs after the game's own handler returns, on whichever thread runs that script. Natives,
  `game_call` and the other script-callback functions work; `script_wait` does nothing. Script contexts left open
  are closed when it returns.
- Only a game script's call triggers it. Calls a plugin makes (from a fiber, a tick, another script point, the
  console) do not.
- Plugin code runs one piece at a time: fibers, tick callbacks and script points never run at once, even though the
  game runs scripts on several threads. A game call that arrives while other plugin code runs gets no callback; it is
  skipped, not queued, so the next call runs it.
- It runs on every such call, possibly many times a frame. Return at once when there is nothing to do, and space
  out heavier work yourself.
- A callback that faults is unregistered and logged. `script_point_unregister(native, fn, user)` removes one;
  `module_unregister` and a plugin reload remove all of the plugin's.
- The host hooks the native's handler for this: `game_hook` on the same handler returns `SHVI_E_FAILED` (on PC for
  the rest of the session), and a handler with a `game_hook` cannot take a script point. Script points cover 16
  natives at most.
- `SHVI_E_UNSUPPORTED` in the simulator and on PS5 for now (the PS5 runtime gives the host no native handlers yet).

## Pictures in the game's UI (ABI 1.18)

`texture_load` and `draw_image` draw over the finished frame: the game's own UI never sees those images. A phone
tile, a menu entry or a notification names its picture by texture dictionary and texture. `ui_texture_add` gives
the game a PNG, JPEG or DDS file's bytes, and the game decodes them into a dictionary of its own, called `name`,
holding one texture also called `name`:

```cpp
// At load, from any thread. The host copies the bytes.
std::vector<std::uint8_t> png = ReadFile(shvi_mod_path("icons/app.png"));
std::uint64_t dict = 0;
shvi::ui_texture_add("myplugin_app", png.data(), static_cast<std::uint32_t>(png.size()), &dict);

// A few frames later (poll it from a script or tick callback):
if (shvi::ui_texture_status("myplugin_app") == SHVI_OK) {
    // Whatever names dictionary "myplugin_app", texture "myplugin_app", shows the picture: game data or a
    // script that takes the names, or the dictionary key (dict) and joaat("myplugin_app") where it wants hashes.
}
```

- The name: 1 to 63 bytes of `a`-`z`, `0`-`9` and `_`, and one no other plugin or the game uses. Prefix it with your
  plugin's name. The same name is used for the dictionary and its one texture.
- The key: some game data and natives take the dictionary's 64-bit key instead of its name. It is the low 64 bits
  of MurmurHash3 x64_128 (seed 0) of the name; `*dictionary` receives it. The texture's hash inside the dictionary
  is `joaat(name)`.
- Formats: what the game's own loader decodes. A PNG becomes BGRA and keeps its alpha; a JPEG becomes BC1 (opaque).
  A DDS keeps its format, and its header must use a FourCC the game reads: `DXT1` to `DXT5`, `ATI1`, `ATI2`, `BC4U`,
  `BC5U`, or `BC7 ` (with the space) for BC7. The DX10 extended header (`DX10`) is not read: write BC7 with the
  `BC7 ` FourCC instead. Keep pictures small: each one stays in the game's memory while it is held.
- `ui_texture_status`: `SHVI_E_NOT_READY` while the game decodes it (a few frames), `SHVI_OK` once it has it,
  `SHVI_E_FAILED` when the file did not decode or the name stayed in use; `shvi.log` says which.
- `ui_texture_remove`, `module_unregister` and unloading the plugin let go of the picture: the game frees it once
  nothing shows it any more. After a hot reload the plugin adds its pictures again under the same names; the host
  waits (up to 10 s) for the game to free the old ones first.
- At most 256 pictures at once (all plugins), 16 MiB a file. Up to 4 decode at the same time; the others wait.
- This adds pictures. It does not replace one of the game's own pictures in place: point the UI at yours instead.
- `SHVI_E_UNSUPPORTED` in the simulator, on PS5 today (its runtime has no backend for it yet; the PS5 FruitBasket
  plugin paints into the game's textures itself), on hosts older than ABI 1.18, and on a build whose profile did not
  find the game's texture loader (`shvi.log`: `gta6: ui textures`).

## ABI and versions

`shvi.h` is append-only (`SHVI_ABI_MAJOR`.`SHVI_ABI_MINOR`, 1.18 in this SDK). Every release ships an
SDK, `shvi-sdk-<version>.tar.gz` / `.zip`. The shvi CLI repository (modpapi/shvi) builds a mod from every template
against it. `shvi/version.h` (`SHVI_SDK_VERSION_STRING`, included by `shvi.h`) and the
archive's `VERSION` and `ABI` files say which release you have. The CLI is released separately
(modpapi/shvi); each CLI release names the SDK it targets by default. `shvi.json` pins `sdk.version`. On first use, `shvi` downloads that SDK release into `~/.shvi/sdk/<version>`.
`--sdk <dir>` or `SHVI_SDK` points at a checkout instead.
