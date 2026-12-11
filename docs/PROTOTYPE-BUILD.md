# Build the JC3 connector prototype (Windows)

This repository now contains a **transport/launcher scaffold** for the host-and-join campaign project. It pins the supplied executable CRC32 (`182012F5`) in `src/game/game_info.cpp` and uses the game-agnostic [JustAddMP core](https://github.com/JustAddMP/core) submodule for Steam/IP sessions, launcher, injection, and generic session UI.

## Important: prototype boundaries

The JC3 game module is deliberately inert. It does not spawn another Rico, synchronize vehicles/AI/missions/destruction, or alter campaign progression. A successful host/join handshake would verify the connector layer only; it would **not** mean campaign co-op is playable. Do not use this build for valuable saves. The separate `jc3mp/packages/medici-toolbox` menu prototype is for JC3:MP servers, not this campaign connector.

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

The build script produces `out\MediciCoop.exe`, `out\medicicoop.dll`, and `out\medicicoop_proxy.dll`. The script has not been executed on Windows in this workspace, so the first Windows build is still a validation step.

## Launch semantics

The generic core launcher supports host and IP-join arguments. Once built and after the game build check passes, the expected prototype forms are:

```text
out\MediciCoop.exe --host
out\MediciCoop.exe --join <host-ip[:port]>
```

Use only with another copy of this exact mod build. The session transport is not yet connected to JC3 gameplay state; both players should leave the session if any error occurs. Do not install the optional `version.dll` proxy into the game folder for this prototype.
