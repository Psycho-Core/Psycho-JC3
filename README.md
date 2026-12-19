# Psycho-JC3

Project notes and a setup template for **Just Cause 3 XXL on PC**:

- [Host-and-join campaign co-op mod roadmap](docs/COOP-MOD-ROADMAP.md)
- [Build and run the vanilla mod-menu / connector prototypes](docs/PROTOTYPE-BUILD.md) — Windows-only instructions; campaign gameplay synchronization is not implemented yet.
- [Vanilla in-game mod menu prototype](docs/PROTOTYPE-BUILD.md) — a native F6 overlay with a guarded named-model spawn action; it is distinct from the [JC3:MP toolbox](jc3mp/README.md).
- [Inspect the local JC3 executable build](tools/inspect-jc3-build.ps1) — read-only PowerShell diagnostic needed to target the correct game build. On Windows, double-click [`inspect-jc3-build.bat`](inspect-jc3-build.bat) or pass the D: drive path explicitly.
- [Set up a separate private JC3:MP server on Windows](docs/SETUP-WINDOWS.md) — an existing multiplayer alternative, not a connector for vanilla campaign saves.
- [Server configuration template](config.example.json)
- [Start the JC3:MP server](start-server.bat)

## Important distinction

The base game is single-player; XXL adds DLC, not co-op. **JC3:MP** is a separate, free Steam mod/client and dedicated-server tool that lets players share a server. Each player needs their own working Just Cause 3 installation and the JC3:MP client. The normal JC3:MP server package includes a freeroam mode and spawn menu, so you can spawn things together without editing your single-player save.

The vanilla menu prototype is for local/offline play only. Do not load it into JC3:MP or another public multiplayer session. Back up your save before testing any mod that changes gameplay.

This repository contains prototype source code and setup notes, not the game or checked-in binaries. A Windows prototype package can be published as a prerelease from GitHub Actions; use the Releases page and read the included build guide before installing it. The vanilla menu exposes experimental, build-guarded model spawning, selected ammo/invulnerability/power toggles, and world time controls; it does not grant/equip weapons or permanently unlock campaign content. XXL/DLC asset coverage and in-game behavior are not verified. It does not redistribute game files. Test offline and back up your save.
