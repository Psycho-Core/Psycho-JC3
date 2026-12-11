// JC3-specific descriptor for the Medici Co-op prototype. The CRC is the user's local executable fingerprint;
// the launcher refuses any executable not explicitly listed here.
#include "mc/game_info.h"

namespace mc {
namespace {

constexpr GameBuild kBuilds[] = {
    {0x182012F5u, "Steam executable fingerprint 2026-12-11 (51,083,264 bytes)"},
};

constexpr GameInfo kInfo = {
    .modName = "MediciCoop",
    .modVersion = "0.0.1",
    .launcherName = L"MediciCoop.exe",
    .dllName = L"medicicoop.dll",
    .iniName = L"MediciCoop.ini",
    .logPrefix = L"medicicoop",
    .envPrefix = "MEDICICOOP_",
    .defaultPort = 38507,
    .steamStatus = "Just Cause 3 co-op prototype",
    .gameName = "Just Cause 3",
    .gameExe = L"JustCause3.exe",
    .steamAppId = 225540,
    .steamInstallDir = L"Just Cause 3",
    .gameArgs = L"",
    .builds = kBuilds,
    .buildCount = sizeof(kBuilds) / sizeof(kBuilds[0]),
    .proxyBuiltName = L"medicicoop_proxy.dll",
    .proxyPointerName = L"medicicoop_path.txt",
    .proxyMarker = "MediciCoop-proxy-dll:v1 (version.dll forwarder that loads medicicoop.dll)",
    .updateId = nullptr,
};

}  // namespace

const GameInfo& GetGameInfo() { return kInfo; }

}  // namespace mc
