# Psycho-JC3

Project notes and a setup template for **Just Cause 3 XXL on PC**:

- [Host-and-join campaign co-op mod feasibility and build plan](docs/COOP-MOD-ROADMAP.md) — the requested custom-mod direction; development is at compatibility research, not yet a working patch.
- [Inspect the local JC3 executable build](tools/inspect-jc3-build.ps1) — read-only PowerShell diagnostic needed to target the correct game build. On Windows, double-click [`inspect-jc3-build.bat`](inspect-jc3-build.bat) or pass the D: drive path explicitly.
- [Set up a separate private JC3:MP server on Windows](docs/SETUP-WINDOWS.md) — an existing multiplayer alternative, not a connector for vanilla campaign saves.
- [Server configuration template](config.example.json)
- [Start the JC3:MP server](start-server.bat)

## Important distinction

The base game is single-player; XXL adds DLC, not co-op. **JC3:MP** is a separate, free Steam mod/client and dedicated-server tool that lets players share a server. Each player needs their own working Just Cause 3 installation and the JC3:MP client. The normal JC3:MP server package includes a freeroam mode and spawn menu, so you can spawn things together without editing your single-player save.

For cheats in the regular single-player game, use a reputable trainer only while offline. Do not use single-player trainers or save editors in multiplayer. Back up saves before changing them.

This repository is a setup guide/template, not the game, a server binary, or a trainer. It does not redistribute game files or third-party mods. Check the linked official JC3:MP documentation for current install details.
