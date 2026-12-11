# JC3 host-and-join co-op mod: feasibility and build plan

## Requested experience

Two Windows PC players can host or join each other's **ordinary Just Cause 3 campaign session**. The host's campaign/save is authoritative; the guest does not write campaign progression locally. Both players can use an in-game sandbox/mod menu for supported vehicles, weapons, items, unlocks, and other actions.

This is a new native game mod plus a connector, not a configuration option in the base game and not a JC3:MP server package. JC3:MP remains a useful, separate multiplayer alternative.

## What host-only progression simplifies—and what it does not

Host-only saving avoids merging two save files. It does **not** make a campaign session automatically multiplayer. The two game processes still have separate simulations. A mod must communicate the host's relevant state to the guest, decide which copy is authoritative, and apply it safely in the guest's running game.

The large unknown is game-specific integration: stable, version-specific ways to find player/game objects, create or update their state, and invoke gameplay systems. The game must be tested on the exact current Steam executable. Existing JC3 mods demonstrate that native hooks and entity tooling exist, but they are not a ready-made campaign co-op layer.

## Proposed architecture

- **Connector/launcher:** find the Steam installation, check the supported executable build, launch both games with the mod enabled, and provide Host / Join by invite or address. It must fail safely on unsupported builds and never overwrite the original executable.
- **Native client mod:** a version-checked, in-process plugin for JC3. It captures local gameplay state, applies received remote state, and renders the menu. It must be offline/private-session only in the first prototype.
- **Session transport:** host-authoritative, authenticated session with protocol/build checks, bounded messages, disconnect handling, and interpolation for remote motion. Do not accept arbitrary guest requests to write host state.
- **Host authority:** host's simulation and campaign are authoritative. Initially, only the host's normal save is written. Guest-side mod state is ephemeral and must not claim to persist host campaign progress.
- **Menu:** separate feature layer that sends validated actions to the host. Start with operations that can be reliably invoked in the game; track each action as verified, experimental, or unsupported.

## Current engineering progress

- **Target executable fingerprint supplied by the user (2026-12-11):** file size `51,083,264` bytes, CRC32 `182012F5`, SHA-256 `A53C2D6B2837F45D97244FC096E68F27BA9036E0582A0D9AADA2E2F222DAC293`. Windows file/product version metadata was unavailable. The local installation path is intentionally not recorded. Treat this as one observed build fingerprint; verify it against both PCs before enabling any game-specific hooks.
- Confirmed a reusable host-authoritative co-op core exists, but it requires a JC3-specific game layer; no JC3 campaign adapter is included.
- Confirmed the JC3 native-mod source base is version-sensitive and not itself a network co-op system.
- Reviewed the user-provided [Steam JC3:MP listing](https://store.steampowered.com/app/619910/Just_Cause_3_Multiplayer_Mod/) and [sbayandin's GitHub repository](https://github.com/sbayandin/Just-Cause-3-Multiplayer-Mod). The latter describes itself as plugins for JC3:MP and contains old plugins; neither source provides the current `JustCause3.exe` build fingerprint or a campaign co-op patch. The Steam listing is for the separate multiplayer client, not the base game executable.
- Added `tools/inspect-jc3-build.ps1`, a read-only local diagnostic that reports the installed executable's version, CRC32, and SHA-256, plus the root `inspect-jc3-build.bat` convenience launcher. It does not edit game files or upload results. It searches Steam's registered libraries (including a D: library); an exact path can also be passed directly. That fingerprint still has to come from a locally installed copy of the base game.
- Added `jc3mp/packages/medici-toolbox`, a Node-smoke-tested menu prototype for a private JC3:MP server (vehicle spawn/tune/top-speed/repair/remove, weapon grant/remove/inventory/refill, health, invulnerability, respawn point/respawn, skin, teleport, object spawn/force/cleanup). It is separate from campaign mode and does not unlock campaign progression.
- Added the JustAddMP core as `external/core` and a JC3-specific launcher descriptor pinned to the supplied CRC32 `182012F5`.
- Added a native D3D11 F6 menu overlay for **local vanilla play** in `src/game/module.cpp`. It has clickable Player / Spawn / World / Unlocks tabs, a runtime model catalog/recent list, guarded model spawning, selected ammo/invulnerability/power events, and world time controls adapted from JC3 Console Thingy. The catalog and game calls are experimental; player movement/health actions and permanent campaign unlocks remain unavailable. No Windows build or in-game test has been run in this workspace. See `docs/PROTOTYPE-BUILD.md` and `docs/THIRD-PARTY-NOTICES.md`.

**Not yet implemented or tested:** Windows build output and in-game verification of menu rendering/spawn behavior; player cheats beyond the spawn action; permanent campaign unlocks; remote Rico/player representation; campaign session player/world replication; and save/progression integration. A core transport handshake alone is not playable co-op.

## Milestones and acceptance tests

### 0. Compatibility and hook spike

- Record the Steam executable version and architecture on both PCs.
- Confirm the current game's render/input hook, clean shutdown, logging, and unmodified-game fallback.
- Test that the mod refuses to run when the executable version is unknown.
- No networking or save changes in this milestone.

**Pass:** an opt-in test build starts the game, reports its detected build, draws a harmless status overlay, and can be removed without modifying game files.

### 1. Host/join and remote-player proof of concept

- Create and join a password-protected two-player session.
- Exchange player transform/rotation and display a remote-player marker or safe placeholder.
- Smooth motion, handle disconnects, and ensure stale packets cannot move the host.

**Pass:** two separate PCs can host/join, see each other's movement in a safe test area, and return to normal single-player after leaving.

### 2. Gameplay synchronization

Add and test one system at a time: player animation/state, vehicle occupancy and movement, weapons/projectiles, damage, tether interactions, spawned objects, destruction/liberation, mission events, and AI. Many systems may require custom replication or may prove too fragile; none should be promised until both clients pass repeatable tests.

**Pass:** each supported feature has a test case, authority rule, failure behavior, and version check.

### 3. In-game sandbox menu

Provide categories such as player, weapons, vehicles, world, and progression. Use host-side validation and label effects clearly. Start with low-risk local/session actions (e.g. teleport, supported vehicle/weapon spawn, health options). Add persistent unlock/progression actions only if the game state can be changed and tested without corrupting saves or breaking mission state.

"Everything possible" is a goal for breadth, not a promise that every hidden game flag, mission, DLC item, or engine action is safe or implementable. Some requests may remain experimental or unsupported.

### 4. Campaign persistence and release hardening

- Host writes only its own save through normal game behavior; the mod does not copy one player's save over the other's.
- Back up saves before any progression feature is tested; test Steam Cloud conflict/recovery behavior.
- Add version negotiation, error reporting, crash-safe teardown, and uninstall instructions.

## Explicit non-goals for the first prototype

- Modifying, replacing, or redistributing the game executable or assets.
- Joining public JC3:MP servers with the co-op patch loaded.
- Claiming campaign co-op works based only on a server connection or overlay.
- Silently copying saves between PCs or using a trainer on a network session.
- Guaranteeing that every campaign mission, NPC, destruction state, or unlock can be synchronized.

## Test environment needed

Both players should use Windows x64 and the same Steam public-branch game build, DLC availability, and mod version. The first successful test must involve two separate game installations/PCs; a local simulation is not proof of network co-op. Record logs and use disposable/backup saves for progression tests.

## Background references

- [JC3:MP package docs](https://just-cause.mp/docs/developing/server-packages) describe the existing separate server model and its bundled chat, freeroam, and spawn-menu packages.
- [JC3 console-thingy source](https://github.com/aaronkirkham/jc3-console-thingy) is an example of a native JC3 mod with spawning and world commands; it is not a multiplayer implementation.
- [JustAddMP core](https://github.com/JustAddMP/core) is a general co-op framework with host-authoritative networking/launcher components. It still requires a game-specific integration layer; it is not a ready-made JC3 campaign co-op mod.
