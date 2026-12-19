# Build the JC3 vanilla menu and connector prototypes (Windows)

This repository now contains a **transport/launcher scaffold** for the host-and-join campaign project. It pins the supplied executable CRC32 (`182012F5`) in `src/game/game_info.cpp` and uses the game-agnostic [JustAddMP core](https://github.com/JustAddMP/core) submodule for Steam/IP sessions, launcher, injection, and generic session UI.

## Important: prototype boundaries

The campaign co-op game module remains inert: it does not create a second Rico or synchronize vehicles/AI/missions/destruction. Separately, the native DLL now draws a clickable **local F6 mod-menu overlay** in vanilla single-player. The vanilla menu now exposes experimental, build-guarded model spawning, selected player event toggles (invulnerability and ammo), and world time/time-scale presets. The Spawn tab searches and paginates the full set of model names observed by its game-resource hook, alongside recent models; its category selector cycles through All, Vehicles, Weapons, Characters, Animals, and Props using name-keyword heuristics. These categories are not authoritative game metadata, and unknown names remain visible under All. Use a keyword filter, Up/Down to select, and PageUp/PageDown or the on-screen arrows to browse results. If the installed XXL/DLC packs expose their resources through the game's model-name lookups, their vehicles, characters, props, and weapon-related models can appear in this catalog. Coverage is not guaranteed until tested against the installed game, and spawning a weapon-related model is not the same as equipping a weapon. Manual model names remain available. Permanent campaign unlocks and save editing are not implemented. The spawn call is adapted from the MIT-licensed [JC3 Console Thingy](https://github.com/aaronkirkham/jc3-console-thingy), whose v1.1 release says it supports the Steam build from 17 December 2025. This workspace cannot run the game, so the overlay and spawn call still need an in-game check. Back up saves and test offline. The separate `jc3mp/packages/medici-toolbox` is for JC3:MP servers, not vanilla campaign.

The launcher is fail-closed: it only starts the exact executable fingerprint currently listed in `src/game/game_info.cpp`. If your father's CRC differs, do not weaken/remove the check; compare/update the compatibility record only after verifying the second binary and its game hooks.

## Requirements

- Windows 10/11 x64.
- Visual Studio 2022 or newer with the x64 C++ toolchain.
- Just Cause 3 installed from Steam; the executable CRC must match the listed build.
- Steam running for Steam friend/invite features. Direct IP transport is provided by the shared core.

## Build

In an existing checkout, initialize the pinned core source:

```text
git submodule update --init --recursive
```

Then from a Developer Command Prompt or ordinary Command Prompt with PowerShell available:

```text
build.cmd
```

The build script produces `out\MediciCoop.exe`, `out\medicicoop.dll`, and `out\medicicoop_proxy.dll`. The Windows workflow builds these on pull requests and pushes to `arena/*` branches. It also runs a portable model-catalog regression test on Linux. To run that test locally with a C++20 compiler:

```text
c++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -pthread tests/model_catalog.test.cpp -o model-catalog-test
./model-catalog-test
```

A passing compile/test verifies code-level behavior only; it does not validate the game offsets, native menu rendering, or spawn/event calls in JC3.

## Launch semantics

The generic core launcher supports host and IP-join arguments. Once built and after the game build check passes, the expected prototype forms are:

```text
out\MediciCoop.exe --host
out\MediciCoop.exe --join <host-ip[:port]>
```

Use `out\MediciCoop.exe` **without host/join arguments** to start the game locally with the native menu. Once in the world, press **F6** to open it. The overlay captures keyboard/mouse/controller input so normal gameplay controls are blocked while it is open, and it requests the game's `ply.pause` event; closing with **F6** or **Esc** requests `ply.unpause` if the pause request was sent. Pause behavior is build/event-dependent; if the game keeps running, the overlay should still capture supported inputs. Never use this local menu in a network session. In **SPAWN**, the catalog grows as the game looks up resources; **REFRESH VIEW** only refreshes the displayed suggestions and does not force a full game scan. Cycle the category selector (All, Vehicles, Weapons, Characters, Animals, Props) and type a few letters or a keyword to filter observed model names, then browse all results with the on-screen arrows or PageUp/PageDown and select with Up/Down or a click. Category membership is guessed from the identifier text; it is not confirmed asset metadata, and All remains the complete observed-name view. Click **SPAWN SELECTED** to request the model. The catalog includes only names observed through the game-resource hook; XXL/DLC coverage depends on those resources being loaded/looked up by the game. Weapon-related model spawns are world objects, not inventory grants. If the list has no match, type a supported model name (letters, numbers, `_` or `-`) yourself. The included `glowstick_yellow` sample can be tried first; successful spawns appear in the recent-model list for quick reuse, and that small history is saved between launches. A cooldown and 50-object per-run cap reduce accidental overload. The **PLAYER** tab has guarded invulnerability/ammo/power event buttons; **WORLD** has time-offset and time-scale presets. `Esc` closes the menu. The **UNLOCKS** tab is explanatory only: spawning a model or changing a temporary power does not unlock it in your campaign save.

Use `--host` / `--join` only for the separate co-op transport prototype. That transport is not connected to JC3 gameplay state; both players should leave the session if any error occurs. Do not install the optional `version.dll` proxy into the game folder for this prototype.
