# Changelog

Every release has a `## [x.y.z]` section here. From 0.1.0 on, release-please writes the sections from the
PR titles merged since the last release (see `docs/VERSIONING.md`), and the release workflow publishes
the section as the release notes. Don't edit this file by hand.

## [0.8.1](https://github.com/modpapi/scripthook-vi/compare/v0.8.0...v0.8.1) (2026-12-14)


### Fixes

* **release:** leave the menu_demo sample out of the player zips ([#66](https://github.com/modpapi/scripthook-vi/issues/66)) ([d225b9a](https://github.com/modpapi/scripthook-vi/commit/d225b9ad49ff184284232e04532b8d43d7a4f035))

## [0.8.0](https://github.com/modpapi/scripthook-vi/compare/v0.7.0...v0.8.0) (2026-12-14)


### Features

* **sdk:** game_tls returns the game's TLS block, also under VODKA and VIctory ([#60](https://github.com/modpapi/scripthook-vi/issues/60)) ([4caa18c](https://github.com/modpapi/scripthook-vi/commit/4caa18cd1181c2da4fcf92125d0964643bb2c209))
* **sdk:** map a native's handler id to its engine hash (native_hash_from_id) ([#61](https://github.com/modpapi/scripthook-vi/issues/61)) ([3c9dca8](https://github.com/modpapi/scripthook-vi/commit/3c9dca87679f6106848f9039dacbbb7a895e2a11))
* **sdk:** script points run plugin code inside the game scripts' run ([#62](https://github.com/modpapi/scripthook-vi/issues/62)) ([c60c281](https://github.com/modpapi/scripthook-vi/commit/c60c281d86dc57b022ac1a7825872fa3613fc7c7))
* **sdk:** ui_texture_add puts a plugin's picture into a texture dictionary of the game's ([#64](https://github.com/modpapi/scripthook-vi/issues/64)) ([b0de1c4](https://github.com/modpapi/scripthook-vi/commit/b0de1c4403622fc7c0ad767edffbe9bc0a715934))

## [0.7.0](https://github.com/modpapi/scripthook-vi/compare/v0.6.0...v0.7.0) (2026-12-14)


### Features

* **hosts:** let the platform give the portable host a game_hook backend ([#57](https://github.com/modpapi/scripthook-vi/issues/57)) ([4d0395c](https://github.com/modpapi/scripthook-vi/commit/4d0395cc488a5a9609302e5f60178529161ae191))


### Fixes

* **core:** prevent crashes and missed reloads in Lua and JavaScript ([#55](https://github.com/modpapi/scripthook-vi/issues/55)) ([ccfdeca](https://github.com/modpapi/scripthook-vi/commit/ccfdeca2edee482dae50e2236e0b209999519861))
* **core:** skip unreadable script entries instead of the whole scan ([#59](https://github.com/modpapi/scripthook-vi/issues/59)) ([265b7c8](https://github.com/modpapi/scripthook-vi/commit/265b7c8950d90535849d75fe540421127f3e40d9))
* **dotnet:** retry loading temporarily locked script assemblies ([#56](https://github.com/modpapi/scripthook-vi/issues/56)) ([56213cd](https://github.com/modpapi/scripthook-vi/commit/56213cd2d274c4b1f4d1f5d18bb6b317300c32d8))

## [0.6.0](https://github.com/modpapi/scripthook-vi/compare/v0.5.0...v0.6.0) (2026-12-13)


### Features

* **nativedb:** name the Bink movie, sprite and map-entity natives ([#49](https://github.com/modpapi/scripthook-vi/issues/49)) ([cee9d10](https://github.com/modpapi/scripthook-vi/commit/cee9d102d7d028b961499b35b1da25593434e69c))
* vehicle pictures in the spawn menu and a vehicle class filter ([#40](https://github.com/modpapi/scripthook-vi/issues/40)) ([28aa5ee](https://github.com/modpapi/scripthook-vi/commit/28aa5eee8a33608d655a613ead81a43b48f8e4d4))


### Fixes

* **dotnet:** limit native return copies to four slots ([#42](https://github.com/modpapi/scripthook-vi/issues/42)) ([ecefa01](https://github.com/modpapi/scripthook-vi/commit/ecefa018d3b45feb531a27cc29191ddc11914694))
* **dotnet:** pass the detour when hooking game code ([#53](https://github.com/modpapi/scripthook-vi/issues/53)) ([c0bf0ad](https://github.com/modpapi/scripthook-vi/commit/c0bf0ad5348402c26bf9d97cf774b852a365d497))
* **dotnet:** preserve native calls when resolving model hashes ([#43](https://github.com/modpapi/scripthook-vi/issues/43)) ([a588eb4](https://github.com/modpapi/scripthook-vi/commit/a588eb4527c93b425086f75b8501416941ae1329))
* **gta6:** check the skipped range for native task pages ([#45](https://github.com/modpapi/scripthook-vi/issues/45)) ([b6c0b8a](https://github.com/modpapi/scripthook-vi/commit/b6c0b8a39e6563ab95da5e33112b93f6906311f7))

## [0.5.0](https://github.com/modpapi/scripthook-vi/compare/v0.4.0...v0.5.0) (2026-12-12)


### Features

* **nativedb:** name the two UI binding natives ([#47](https://github.com/modpapi/scripthook-vi/issues/47)) ([1c13ee4](https://github.com/modpapi/scripthook-vi/commit/1c13ee4336f408c7a0794d42a95bee4f93165fe3))
* **sdk:** find, call and hook game code from plugins and scripts (ABI 1.14) ([#46](https://github.com/modpapi/scripthook-vi/issues/46)) ([cc8eaf0](https://github.com/modpapi/scripthook-vi/commit/cc8eaf09cc09c756d601f00df0116342f95780ca))
* **sdk:** game_image in the plugin API (ABI 1.13) ([#44](https://github.com/modpapi/scripthook-vi/issues/44)) ([35f171f](https://github.com/modpapi/scripthook-vi/commit/35f171f6e3699853522bcdc7f9d2cd86c8f924b1))

## [0.4.0](https://github.com/modpapi/scripthook-vi/compare/v0.3.1...v0.4.0) (2026-12-11)


### Features

* **release:** game build registry and a release manifest for tools ([#38](https://github.com/modpapi/scripthook-vi/issues/38)) ([6833933](https://github.com/modpapi/scripthook-vi/commit/6833933ff12d77ec8c6a8c1d38f8466c3b174eb6))

## [0.3.1](https://github.com/modpapi/scripthook-vi/compare/v0.3.0...v0.3.1) (2026-12-11)


### Fixes

* **sdk:** restore shvi_add_ps5_loader and load the PS5 add-on ([#36](https://github.com/modpapi/scripthook-vi/issues/36)) ([38e93ce](https://github.com/modpapi/scripthook-vi/commit/38e93cea610078799276fec9cad53204b5def614))

## [0.3.0](https://github.com/modpapi/scripthook-vi/compare/v0.2.0...v0.3.0) (2026-12-11)


### Features

* run Lua, JavaScript and C# scripts as plugins ([#34](https://github.com/modpapi/scripthook-vi/issues/34)) ([2322ad6](https://github.com/modpapi/scripthook-vi/commit/2322ad63c986b1cd85075f2c15777b326d2474f5))

## [0.2.0](https://github.com/modpapi/scripthook-vi/compare/v0.1.0...v0.2.0) (2026-12-11)


### Features

* **ps5:** implement ped_create (ABI 1.12) for PS5 runtime ([5cb07f6](https://github.com/modpapi/scripthook-vi/commit/5cb07f6cb99d7f51b02ba5681099074bb4d7f737))
* **sdk:** ped_create spawns a ped in one call ([#28](https://github.com/modpapi/scripthook-vi/issues/28)) ([e61d4ce](https://github.com/modpapi/scripthook-vi/commit/e61d4ce640e4eb5250c9507c23a83a4475ce3d99))


### Fixes

* **ps5:** make ped_create compile and keep unsupported builds unsupported ([#31](https://github.com/modpapi/scripthook-vi/issues/31)) ([58ccfaa](https://github.com/modpapi/scripthook-vi/commit/58ccfaa72f7784c3b01bcac70ca1767316149b66))

## [0.1.0] - 2026-12-10

The first release. Pre-alpha: story mode only, stay offline. Target: GTA VI Xbox Series exe 1.0.2.1
(PE timestamp 1794606036) on Windows under a VIctory-based layer, and the PS5 game 01.002.001 on a
jailbroken console. There is no GTA VI PC build yet.

### Hook and runtime (PC)

- Script hook core: signature scan of the mapped image, native invoker with handler-id checks, fiber
  scripts on the game's script thread, crash reports with minidumps (`shvi_crash.exe`).
- Fail-closed online guard: plugins run only in story mode, and the guard latches off for the session on
  an online session or a loaded anti-cheat client.
- D3D12 overlay (Dear ImGui) for menus, text, rectangles and images.
- The core is `ScriptHookVI.dll` (PC) and `ScriptHookVI.elf` (PS5).
- Four ways to start: an `xinput1_4.dll` proxy beside `larp.exe` (larp imports it), a layer's mods folder
  (unpatched VIctory, its forks, darner; new), `VICTORY_LOAD_DLLS` with `hosts/victory/load_host_dlls.patch`,
  and a `dinput8.dll` proxy for the future PC build.
- Hot reload of plugins (`shvi\hot_reload.on`): edit, rebuild, and the plugin reloads in the running game.
- In-game native console and native call tracer (`shvi\console.on`).
- Native fault cut-off: a native that faults 3 plugin calls in a row is switched off for the session.

### Plugin ABI 1.11 and SDK

- C ABI (`shvi/shvi.h`) and C++ wrappers (`shvi/shvi.hpp`): natives, script fibers, keyboard and pad
  input, callbacks, async native tasks, script contexts, HUD help text and subtitles.
- New in 1.11: `input_block` (hide keys and pad navigation from the game while a menu is open), `notify`
  (on-screen notifications), `texture_load` and `draw_image` (PNG/JPEG/BMP in the overlay).
- Typed NativeDB headers (`natives_full.hpp`, `natives_vi.hpp`) and a menu toolkit (`ui.hpp`, `vi_ui.hpp`).
- `shvi` CLI: `shvi new`, `shvi build --target pc|ps5`, `shvi test` (simulator), `shvi package`,
  `shvi doctor`, `shvi sdk install`.
- Every release ships the SDK (`shvi-sdk-<version>.tar.gz` / `.zip`) and publishes it only after a mod
  from every CLI template has been built, tested and packaged against that archive on Windows and Linux.
  `shvi/version.h` (`SHVI_SDK_VERSION_STRING`) and the archive's `VERSION` and `ABI` files name the release.

### NativeDB

- 6,829 natives of build 1794606036 with handler ids and RVAs. Default table: behaviour-checked names only.
  `native_table_full.json` (in the release zips under `extras/`) binds all of them.

### Samples

- `trainer.asi` (F4): 181 features in player, weapons, vehicle, spawn, teleport, time, weather and world.
  `menu_demo.asi` and `hello_engine.asi` as starting points.

### PS5

- `ScriptHookVI.elf` starts the runtime inside the game: script tick, pad hook (L1+R3 opens the menu) and the
  GPU menu overlay. Mods are PS5 images built by the CLI. The online guard is not connected on PS5.

### Known limits

- The features new in this release (mods-folder start, input blocking, notifications, images, console,
  tracer, hot reload, fault cut-off) pass the offline tests but were not yet run in the game.
- Signatures, offsets and native tables are per game build. Other builds need a new profile.
