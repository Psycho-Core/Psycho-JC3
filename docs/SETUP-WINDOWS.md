# Private JC3:MP server on Windows

This sets up a **private freeroam session** for you and your father. JC3:MP is a community multiplayer mod, not built-in campaign co-op. Both of you need your own Just Cause 3 PC installation and the separate JC3:MP client.

## 1. Install the multiplayer client and server

1. In Steam, install and launch **Just Cause 3** once on each PC. Confirm the XXL DLC is installed from the game's Properties → DLC page.
2. Install **[Just Cause 3: Multiplayer Mod](https://store.steampowered.com/app/619910/Just_Cause_3_Multiplayer_Mod/)** from Steam on each PC. This is separate from the base game.
3. On the PC that will host, open Steam Library and switch the library filter to **Tools**. Install **Just Cause 3: Multiplayer - Dedicated Server** (Steam app 619960). You can host on your own PC; it must remain on and connected while you play.
4. Start the dedicated server once so it can create its default `config.json`, then stop it. Find the installed server folder using Steam → Manage → Browse local files.

The latest official JC3MP site lists client/server updates and documentation: [JC3MP home](https://just-cause.mp/) · [official hosting docs](https://just-cause.mp/docs/hosting/linux-server-setup) · [server configuration reference](https://just-cause.mp/docs/hosting/server-configuration).

## 2. Make it private and keep freeroam/spawn menu

1. Copy this repo's `config.example.json` into the dedicated-server folder as `config.json` (or edit the config the server generated).
2. **Change** `password` to a private password and share it only with your father. Keep `announce` set to `false` for a private server. Keep `host` as `0.0.0.0`.
3. `maxPlayers: 2` is enough for the two of you; increase it if desired. Keep `requiredDLC: []` unless you intentionally want to reject players who lack specified DLC.
4. Start the server with this repo's `start-server.bat` copied into the server folder, or run the server executable from that folder.
5. Do not create a non-empty `packages` folder unless you know how to populate it. Current JC3MP builds load their bundled `chat`, `freeroam`, and `spawn-menu` packages automatically when no custom packages are installed. Creating a `packages` folder with custom subfolders replaces that bundled set unless you copy the defaults in first. See [package docs](https://just-cause.mp/docs/developing/server-packages).

The bundled freeroam spawn menu is the easiest multiplayer “mod menu”: it provides the server's supported spawn options. Open it using the menu key shown in JC3:MP's current controls/settings (the bind can differ between builds). If no spawn menu appears, check the server console for the bundled `spawn-menu` package loading. What each client can load still depends on their installed game/DLC. XXL includes the Air, Land & Sea expansions and extra content, but it does not turn the single-player campaign into co-op.

## 3. Let your father connect

- **Same home network:** Launch JC3:MP on both PCs and use its server browser to find the server, or use its direct-connect option if shown. Use the host PC's local IPv4 address (for example, `192.168.x.x`) and the server's game port, normally `4200`.
- **Different homes:** On the host router, forward the server ports below to the host PC's local address; allow them through Windows Defender Firewall. Give your father your public IP and game port, and have him connect through the JC3:MP browser/direct-connect option. **Never share your Windows/Steam password.**

| Purpose | Default port |
|---|---:|
| Game | 4200 |
| Query | 4201 |
| Steam | 4202 |
| Package download (HTTP) | 4203 |

These are the documented defaults; if you changed them in `config.json`, forward the matching values instead. Create firewall/router rules for the protocol(s) indicated by the current JC3MP hosting docs or your server's config/version. A server can appear to start even when the HTTP package port is unreachable, but joining clients may then fail to download packages.

If port forwarding does not work, your ISP may use carrier-grade NAT (CGNAT), which prevents ordinary inbound hosting. Ask the ISP whether you have a public IPv4 address, or use a hosted JC3:MP server instead. Do not disable your firewall entirely.

## 4. Spawning, unlocking, and single-player cheats

- **Together on your private server:** Use the JC3MP freeroam spawn menu for server-supported vehicles/items. You do not need an external cheat trainer for the multiplayer sandbox.
- **Unlock campaign progression:** A server spawn menu is not the same as permanently unlocking items in the vanilla campaign save. Unlocks in the campaign are normally progression/save data. Trainers or save editors can break saves or achievements; make a backup first.
- **Single-player trainer:** If you want unlimited health/ammo or other cheats in the ordinary game, use a reputable, version-compatible trainer in single-player/offline only. I have not bundled an executable trainer in this repository. Avoid unofficial reuploads and do not run a trainer while connected to JC3:MP or other public servers.

## Troubleshooting checklist

- Both clients have launched the same current JC3:MP release from Steam and can launch the base game.
- The server is running and you are connecting to the **game port** (default 4200), not the query or HTTP port.
- `config.json` is next to the server executable and contains valid JSON; do not leave the example password unchanged.
- For remote connections, check Windows Firewall and router forwarding, then check whether your ISP uses CGNAT.
- If JC3MP crashes on a recent Windows build, check current announcements and the official community support channels before applying third-party fixes.

## References

- [JC3MP official site and announcements](https://just-cause.mp/)
- [Official server setup and networking docs](https://just-cause.mp/docs/hosting/linux-server-setup)
- [Official server config reference, including DLC IDs](https://just-cause.mp/docs/hosting/server-configuration)
- [Official server package/spawn-menu documentation](https://just-cause.mp/docs/developing/server-packages)
- [Steam JC3MP client](https://store.steampowered.com/app/619910/Just_Cause_3_Multiplayer_Mod/)
- [Steam Just Cause 3 store page / XXL details](https://store.steampowered.com/app/225540/Just_Cause_3/)
