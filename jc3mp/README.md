# Medici Toolbox (JC3:MP package prototype)

A custom in-game WebUI toolbox for a **private JC3:MP freeroam server**. Open it with `/toolbox` in chat. It currently requests vehicle spawn, weapon grant, health restore, invulnerability toggle, and teleport through server-authoritative handlers.

## Important boundary

This is **not** a patcher for vanilla Just Cause 3 campaign sessions. It cannot make a normal campaign save joinable, sync story progression, or persist campaign unlocks. The Progression page intentionally explains that limitation. This is a first menu prototype for JC3:MP, separate from the campaign co-op work in `docs/COOP-MOD-ROADMAP.md`.

The prototype accepts numeric model hashes. A valid number does not guarantee the game recognizes the model; unsupported or DLC-only models can fail to spawn. The menu validates numeric ranges and the server rate-limits actions, but use it only on a password-protected server you control. Do not install it on a public server.

## Install

1. Install the current JC3:MP Dedicated Server tool from Steam and start it once.
2. Stop the server. In its installation directory, the bundled packages are under `data/example-server-packages`.
3. If the server folder already has a `packages` directory, back it up first. If it does not, copy the **contents** of `data/example-server-packages` into a new `packages` directory. A non-empty custom `packages` directory replaces the bundled defaults.
4. Copy `jc3mp/packages/medici-toolbox` from this repository into the server's `packages` directory. Expected path: `packages/medici-toolbox/package.json`.
5. Restart the server. In the server console, confirm it logs `[medici-toolbox] loaded`.
6. Join using the JC3:MP client, open chat, type `/toolbox`, and click **CLOSE** to return to the game.

## Currently implemented

- `/toolbox` opens a dark, responsive menu with Player, Arsenal, Vehicles, World, and Progression tabs.
- Player: set health to 100, toggle the server `invulnerable` flag, respawn at the configured respawn point, set a skin/model name, and teleport to entered coordinates.
- Arsenal: grant/equip or remove a weapon by numeric model hash; ammo is capped.
- Vehicles: spawn by numeric model hash; tune color, nitro and turbo jump; repair or remove the last vehicle spawned through this menu.
- Objects: spawn a GameObject by model name, with a 25-object cap per player and a cleanup action.
- World/Progression: clearly disabled notices; no claims of working campaign unlocks or unsupported world edits.
- Server validates input ranges and throttles requests. The menu sends requests to the server; it does not spawn entities locally.

## Smoke test

From the repository root, run `node jc3mp/tests/toolbox-smoke.test.cjs`. The test stubs the JC3:MP runtime and checks command registration, server-side request validation, spawn/give/health/invulnerability/teleport calls, and rate limiting. It does not replace an in-game test.

## Limitations / testing status

This package uses the documented JC3:MP JavaScript/WebUI APIs but has not yet been executed against a Windows JC3:MP server/client in this workspace. It is a prototype, not a release. Verify the console messages and each action in a backed-up, password-protected test server before regular use. The current menu does not include a complete spawn catalog, admin identity list, every NPC/prop, permanent unlocks, or campaign support.
