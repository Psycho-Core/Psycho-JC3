# Medici Toolbox (JC3:MP package prototype)

A custom in-game WebUI toolbox for a **private JC3:MP freeroam server**. Open it with `/toolbox` in chat. The menu sends supported actions to validated server-side handlers; it is not a campaign cheat menu.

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

## Simple instructions: how to use it

1. Follow the install steps above and start your **private JC3:MP server**.
2. Join that server with the JC3:MP client. This is not used from the normal single-player campaign menu.
3. Open in-game chat, type `/toolbox`, and press Enter.
4. Click a tab at the top (Player, Arsenal, Vehicles, or Objects) and use its buttons. The message at the bottom tells you whether the server accepted the request.
5. Click **CLOSE** (the X at the top) to return to playing. Type `/toolbox` again whenever you want the menu back.

For example, to spawn a car: open **Vehicles**, enter a supported vehicle model hash (a number), click **SPAWN NEAR ME**, then use the tune/repair/respawn/enter/bring-near-me/remove buttons on that last toolbox vehicle. To see your current coordinates, open **Player** and press **REFRESH**; **FILL TELEPORT COORDINATES** copies them into the teleport boxes. To teleport, replace those numbers with the destination X, Y and Z and press **SET POSITION**.

## Currently implemented

- `/toolbox` opens a responsive menu with Player, Arsenal, Vehicles, Objects, World, and Progression tabs.
- Player: view health, invulnerability, coordinates and current vehicle hash; set health to 100; toggle invulnerability; set a respawn point; respawn there; set a skin/model name; and teleport to entered coordinates.
- Arsenal: grant/equip or remove a weapon by numeric model hash; inspect inventory; refill ammo for carried weapons; or remove all carried weapons.
- Vehicles: spawn by numeric model hash; tune color, nitro and turbo jump; repair, respawn, enter, bring near the player or remove the last toolbox vehicle; set top speed where the vehicle exposes car handling.
- Objects: spawn a GameObject by model name, apply a bounded force to the last object, with a 25-object cap per player and a cleanup action.
- World/Progression: clearly disabled notices; no claims of working campaign unlocks or unsupported world edits.
- Server validates input ranges and throttles requests. Actions are handled server-side, not spawned locally by the menu.

## Smoke test

From the repository root, run `node jc3mp/tests/toolbox-smoke.test.cjs`. The test stubs the JC3:MP runtime and checks command registration, request validation, weapon inventory/ammo actions, vehicle/object actions, player actions, and rate limiting. It does not replace an in-game test.

## Limitations / testing status

This package uses the documented JC3:MP JavaScript/WebUI APIs but has not yet been executed against a Windows JC3:MP server/client in this workspace. It is a prototype, not a release. Verify the console messages and each action in a backed-up, password-protected test server before regular use. The current menu does not include a complete spawn catalog, admin identity list, every NPC/prop, permanent unlocks, or campaign support.
