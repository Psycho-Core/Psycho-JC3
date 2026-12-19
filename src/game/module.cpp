// Native, local-only Just Cause 3 menu prototype.
// The F6 overlay uses the shared core's D3D11 renderer and input capture. The model-spawn call is guarded by the
// known Steam-build marker and the launcher also refuses executables outside game_info.cpp's CRC allowlist.
// No network session or campaign save file is modified by this menu.
#include "mc/game_module.h"

#include "core/log.h"
#include "core/config.h"
#include "dll/ui_input.h"
#include "model_catalog.h"

#include <Windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace mc {
namespace {

constexpr uintptr_t kSpawnSystemRva = 0x2F18998ull;
constexpr uintptr_t kSpawnFunctionRva = 0xE97DA0ull;
constexpr uintptr_t kBuildMarkerRva = 0x2305658ull;
constexpr uintptr_t kGameEventRva = 0x719D0ull;
constexpr uintptr_t kDayCyclePointerRva = 0x2F17250ull;
constexpr uintptr_t kSetDayOffsetRva = 0x52CD20ull;
constexpr uintptr_t kModelLookupCallRva = 0xEBFBD7ull;
constexpr uint32_t kModelNamePropertyHash = 0xF71C2A21u;
constexpr uint32_t kExpectedBuildMarker = 0x6c617641u;
constexpr uint32_t kSpawnFlags = 0x2013Cu;
constexpr size_t kMaxSpawnedObjectsPerRun = 50;
constexpr uint64_t kSpawnCooldownMs = 500;

struct Vec3 {
    float x, y, z;
};
struct Vec4 {
    float x, y, z, w;
};
struct Matrix4 {
    Vec4 row[4];
};
struct Character {
    uint8_t padding[0x2830];
    Matrix4 transform;
};
struct PlayerAimControl {
    uint8_t padding[0x14C];
    Vec3 aimPosition;
};
struct Player {
    uint8_t padding[0x100];
    Character* character;
    uint8_t padding2[0x40];
    PlayerAimControl* aimControl;
};
struct NetworkPlayer {
    uint8_t padding[0x128];
    std::shared_ptr<Player> player;
    std::shared_ptr<Character> character;
};
struct NetworkPlayerManager {
    uint8_t padding[0x48];
    NetworkPlayer* localPlayer;
};
static_assert(offsetof(Character, transform) == 0x2830);
static_assert(offsetof(PlayerAimControl, aimPosition) == 0x14C);
static_assert(offsetof(Player, character) == 0x100);
static_assert(offsetof(Player, aimControl) == 0x148);
static_assert(offsetof(NetworkPlayer, player) == 0x128);
static_assert(offsetof(NetworkPlayerManager, localPlayer) == 0x48);

struct SpawnedObject;
using SpawnedObjects = std::vector<std::shared_ptr<SpawnedObject>>;
using SpawnCallback = void(__cdecl*)(const SpawnedObjects&, void*);
using SpawnFunction = void(__fastcall*)(void*, const char*, Matrix4, uint32_t, SpawnCallback, void*);

#pragma pack(push, 1)
struct PropertyFileEntry {
    uint32_t hash;
    uint32_t data;
    uint8_t type;
};
struct PropertyFileResult {
    uint8_t* base;
    PropertyFileEntry* entry;
    uint8_t error;
};
#pragma pack(pop)
static_assert(sizeof(PropertyFileEntry) == 9);
static_assert(sizeof(PropertyFileResult) == 17);
using PropertyLookup = PropertyFileResult*(__fastcall*)(void*, PropertyFileResult*, uint32_t);

struct SpawnRequest {
    std::string model;
};

struct MenuState {
    bool open = false;
    bool gameBuildSupported = false;
    bool modelFieldFocused = true;
    int page = 0;
    std::string modelName;
    std::string modelFilter;
    ModelCategory modelCategory = ModelCategory::All;
    ModelCategory cachedCategory = ModelCategory::Count;
    int suggestionOffset = 0;
    int recentIndex = -1;
    std::string cachedModelQuery;
    uint64_t cachedCatalogGeneration = UINT64_MAX;
    uint64_t cachedRecentGeneration = UINT64_MAX;
    std::vector<std::string> modelChoices;
    std::string message = "TYPE A MODEL NAME, THEN CLICK SPAWN";
    bool previousF6Down = false;
};

MenuState g_menu;
std::atomic<bool> g_networkSessionActive{false};
std::mutex g_messageMutex;
std::mutex g_recentMutex;
std::vector<std::string> g_recentModels;
ModelCatalog g_modelCatalog;
std::atomic<uint64_t> g_recentGeneration{0};
std::atomic<size_t> g_spawnedObjectCount{0};
std::atomic<size_t> g_pendingSpawnRequests{0};
uint64_t g_lastSpawnTick = 0;
PropertyLookup g_originalPropertyLookup = nullptr;
void* g_catalogRelay = nullptr;
bool g_modelCatalogHookInstalled = false;
bool g_gamePauseRequestedByMenu = false;

void SetMessage(std::string message) {
    std::lock_guard<std::mutex> lock(g_messageMutex);
    g_menu.message = std::move(message);
}

std::string GetMessage() {
    std::lock_guard<std::mutex> lock(g_messageMutex);
    return g_menu.message;
}

std::string FoldModelName(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::vector<std::string> ModelChoices() {
    const std::string query = FoldModelName(g_menu.modelFilter);
    const ModelCategory category = g_menu.modelCategory;
    const uint64_t catalogGeneration = g_modelCatalog.Generation();
    const uint64_t recentGeneration = g_recentGeneration.load(std::memory_order_relaxed);
    if (g_menu.cachedModelQuery == query && g_menu.cachedCategory == category &&
        g_menu.cachedCatalogGeneration == catalogGeneration &&
        g_menu.cachedRecentGeneration == recentGeneration) return g_menu.modelChoices;
    if (g_menu.cachedModelQuery != query || g_menu.cachedCategory != category) g_menu.suggestionOffset = 0;
    g_menu.recentIndex = -1;

    std::vector<std::string> choices;
    auto add = [&](const std::string& name) {
        if (!ModelNameMatchesCategory(name, category) ||
            (!query.empty() && FoldModelName(name).find(query) == std::string::npos)) return;
        if (std::find(choices.begin(), choices.end(), name) == choices.end()) choices.push_back(name);
    };
    auto addRecent = [&] {
        std::lock_guard<std::mutex> lock(g_recentMutex);
        for (const auto& name : g_recentModels) add(name);
    };
    auto addCatalog = [&] {
        for (const auto& name : g_modelCatalog.Search(query)) add(name);
    };
    if (query.empty()) {
        addRecent();
        addCatalog();
    } else {
        addCatalog();
        addRecent();
    }
    if (choices.empty() && query.empty()) choices.push_back("glowstick_yellow");

    g_menu.cachedModelQuery = query;
    g_menu.cachedCategory = category;
    g_menu.cachedCatalogGeneration = catalogGeneration;
    g_menu.cachedRecentGeneration = recentGeneration;
    g_menu.modelChoices = choices;
    return choices;
}

void RememberModel(const std::string& model) {
    std::lock_guard<std::mutex> lock(g_recentMutex);
    g_recentModels.erase(std::remove(g_recentModels.begin(), g_recentModels.end(), model), g_recentModels.end());
    g_recentModels.insert(g_recentModels.begin(), model);
    if (g_recentModels.size() > 4) g_recentModels.resize(4);
    g_recentGeneration.fetch_add(1, std::memory_order_relaxed);
}

bool SafeModelName(const std::string& name);

void LoadRecentModels() {
    const std::string saved = core::Config::Get().GetFileString("menu_recent_models");
    std::vector<std::string> models;
    size_t start = 0;
    while (start < saved.size()) {
        const size_t end = saved.find(',', start);
        const std::string model = saved.substr(start, end == std::string::npos ? end : end - start);
        if (SafeModelName(model)) models.push_back(model);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    for (auto it = models.rbegin(); it != models.rend(); ++it) RememberModel(*it);
}

void SaveRecentModels() {
    std::vector<std::string> models;
    {
        std::lock_guard<std::mutex> lock(g_recentMutex);
        models = g_recentModels;
    }
    std::string value;
    for (const auto& model : models) {
        if (!value.empty()) value.push_back(',');
        value += model;
    }
    if (!core::Config::Get().Set("menu_recent_models", value))
        MC_LOG_WARN("JC3 local menu: unable to save model history");
}

size_t ModelCatalogCount() { return g_modelCatalog.Count(); }

uintptr_t GameAddress(uintptr_t rva) {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"JustCause3.exe"));
    return base ? base + rva : 0;
}

bool SafeModelName(const std::string& name) {
    if (name.empty() || name.size() > 80) return false;
    return std::all_of(name.begin(), name.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

void CaptureModelName(const PropertyFileResult& result) {
    if (!result.base || !result.entry) return;
    const char* name = reinterpret_cast<const char*>(result.base + result.entry->data);
    size_t length = 0;
    while (length <= 80 && name[length] != '\0') ++length;
    if (length == 0 || length > 80) return;
    std::string model(name, length);
    if (!SafeModelName(model)) return;
    g_modelCatalog.Add(std::move(model));
}

PropertyFileResult* __fastcall PropertyLookupDetour(void* file, PropertyFileResult* buffer, uint32_t hash) {
    const auto original = g_originalPropertyLookup;
    if (!original) return nullptr;
    PropertyFileResult model{};
    try {
        original(file, &model, kModelNamePropertyHash);
        CaptureModelName(model);
    } catch (...) {
        // Catalog collection is optional; preserve the game's original lookup if allocation/formatting fails.
    }
    return original(file, buffer, hash);
}

void* AllocateRelayNear(uintptr_t address) {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    const uintptr_t granularity = info.dwAllocationGranularity ? info.dwAllocationGranularity : 0x10000;
    const uintptr_t aligned = address & ~(granularity - 1);
    constexpr uintptr_t kDistance = 0x70000000ull;
    for (uintptr_t offset = granularity; offset < kDistance; offset += granularity) {
        const uintptr_t candidates[] = {aligned + offset, aligned > offset ? aligned - offset : 0};
        for (const uintptr_t candidate : candidates) {
            if (!candidate) continue;
            const int64_t delta = static_cast<int64_t>(candidate) - static_cast<int64_t>(address + 5);
            if (delta < INT32_MIN || delta > INT32_MAX) continue;
            void* memory = VirtualAlloc(reinterpret_cast<void*>(candidate), granularity,
                                        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (memory) return memory;
        }
    }
    return nullptr;
}

bool InstallModelCatalogHook() {
    if (g_catalogRelay) return true;
    const uintptr_t callSite = GameAddress(kModelLookupCallRva);
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"JustCause3.exe"));
    if (!callSite || !base || *reinterpret_cast<const uint8_t*>(callSite) != 0xE8) return false;

    int32_t callDisplacement = 0;
    std::memcpy(&callDisplacement, reinterpret_cast<const void*>(callSite + 1), sizeof(callDisplacement));
    const uintptr_t originalTarget = static_cast<uintptr_t>(static_cast<int64_t>(callSite + 5) + callDisplacement);
    if (originalTarget < base || originalTarget >= base + 0x4000000ull) return false;

    void* relay = AllocateRelayNear(callSite);
    if (!relay) return false;
    uint8_t relayCode[12] = {0x48, 0xB8};  // mov rax, imm64; jmp rax
    const uintptr_t detourAddress = reinterpret_cast<uintptr_t>(&PropertyLookupDetour);
    std::memcpy(relayCode + 2, &detourAddress, sizeof(detourAddress));
    relayCode[10] = 0xFF;
    relayCode[11] = 0xE0;
    std::memcpy(relay, relayCode, sizeof(relayCode));
    DWORD relayProtection = 0;
    if (!VirtualProtect(relay, sizeof(relayCode), PAGE_EXECUTE_READ, &relayProtection)) return false;
    FlushInstructionCache(GetCurrentProcess(), relay, sizeof(relayCode));

    const int64_t relayDisplacement = static_cast<int64_t>(reinterpret_cast<uintptr_t>(relay)) -
                                      static_cast<int64_t>(callSite + 5);
    if (relayDisplacement < INT32_MIN || relayDisplacement > INT32_MAX) return false;

    DWORD oldProtection = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(callSite), 5, PAGE_EXECUTE_READWRITE, &oldProtection)) return false;
    g_originalPropertyLookup = reinterpret_cast<PropertyLookup>(originalTarget);
    uint8_t patch[5] = {0xE8};
    const auto relative = static_cast<int32_t>(relayDisplacement);
    std::memcpy(patch + 1, &relative, sizeof(relative));
    std::memcpy(reinterpret_cast<void*>(callSite), patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(callSite), sizeof(patch));
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(callSite), 5, oldProtection, &ignored);
    g_catalogRelay = relay;
    return true;
}

bool LocalPlayerReady() {
    const uintptr_t playerAddress = GameAddress(0x2F36958ull);
    if (!playerAddress) return false;
    auto* manager = *reinterpret_cast<NetworkPlayerManager**>(playerAddress);
    return manager && manager->localPlayer && manager->localPlayer->player &&
           manager->localPlayer->player->character && manager->localPlayer->player->aimControl;
}

void SpawnFinished(const SpawnedObjects& objects, void* userData) {
    g_pendingSpawnRequests.fetch_sub(1, std::memory_order_relaxed);
    std::unique_ptr<SpawnRequest> request(static_cast<SpawnRequest*>(userData));
    if (!request) return;
    if (objects.empty()) {
        SetMessage("NO MATCH FOUND - CHECK THE MODEL NAME");
    } else {
        g_spawnedObjectCount.fetch_add(objects.size(), std::memory_order_relaxed);
        RememberModel(request->model);
        SaveRecentModels();
        SetMessage("SPAWNED " + request->model);
    }
}

bool SpawnModel(const std::string& modelName) {
    if (g_networkSessionActive.load(std::memory_order_relaxed)) {
        SetMessage("LOCAL MENU ONLY - LEAVE THE NETWORK SESSION FIRST");
        return false;
    }
    if (!g_menu.gameBuildSupported) {
        SetMessage("SPAWN DISABLED: GAME BUILD CHECK FAILED");
        return false;
    }
    if (!SafeModelName(modelName)) {
        SetMessage("USE 1-80 LETTERS, NUMBERS, _ OR -");
        return false;
    }

    const uintptr_t managerAddress = GameAddress(kSpawnSystemRva);
    const uintptr_t functionAddress = GameAddress(kSpawnFunctionRva);
    const uintptr_t playerAddress = GameAddress(0x2F36958ull);
    if (!managerAddress || !functionAddress || !playerAddress) {
        SetMessage("GAME SPAWN API IS NOT AVAILABLE");
        return false;
    }

    auto* manager = *reinterpret_cast<NetworkPlayerManager**>(playerAddress);
    if (!manager || !manager->localPlayer || !manager->localPlayer->player) {
        SetMessage("WAIT UNTIL YOU ARE IN THE GAME WORLD");
        return false;
    }
    auto& player = *manager->localPlayer->player;
    if (!player.character || !player.aimControl) {
        SetMessage("PLAYER SPAWN POSITION IS NOT READY");
        return false;
    }

    Matrix4 transform = player.character->transform;
    const Vec3 aim = player.aimControl->aimPosition;
    transform.row[3].x = aim.x;
    transform.row[3].y = aim.y + 1.0f;
    transform.row[3].z = aim.z;

    void* spawnSystem = *reinterpret_cast<void**>(managerAddress);
    if (!spawnSystem) {
        SetMessage("GAME SPAWN SYSTEM IS NOT READY");
        return false;
    }

    const uint64_t now = GetTickCount64();
    if (now - g_lastSpawnTick < kSpawnCooldownMs) {
        SetMessage("WAIT A MOMENT BEFORE SPAWNING AGAIN");
        return false;
    }
    if (g_spawnedObjectCount.load(std::memory_order_relaxed) +
            g_pendingSpawnRequests.load(std::memory_order_relaxed) >= kMaxSpawnedObjectsPerRun) {
        SetMessage("LOCAL SPAWN SAFETY LIMIT REACHED (50 OBJECTS)");
        return false;
    }
    g_lastSpawnTick = now;
    auto spawn = reinterpret_cast<SpawnFunction>(functionAddress);
    g_menu.recentIndex = -1;
    auto* request = new SpawnRequest{modelName};
    g_pendingSpawnRequests.fetch_add(1, std::memory_order_relaxed);
    try {
        spawn(spawnSystem, modelName.c_str(), transform, kSpawnFlags, &SpawnFinished, request);
    } catch (...) {
        g_pendingSpawnRequests.fetch_sub(1, std::memory_order_relaxed);
        delete request;
        SetMessage("SPAWN FAILED - TRY A DIFFERENT MODEL NAME");
        return false;
    }
    SetMessage("SPAWN REQUEST SENT");
    return true;
}

bool TriggerKnownEvent(const char* eventName) {
    if (g_networkSessionActive.load(std::memory_order_relaxed)) {
        SetMessage("LOCAL MENU ONLY - LEAVE THE NETWORK SESSION FIRST");
        return false;
    }
    static constexpr const char* kAllowedEvents[] = {
        "ply.invulnerable", "ply.vulnerable", "ply.pause", "ply.unpause",
        "ply.unlimitedammo.enable", "ply.unlimitedammo.disable", "ply.ammo.givemax",
        "ply.bavarium.upgrade.enable", "ply.bavarium.upgrade.disable",
        "ply.lacrima.forcefield.enable", "ply.lacrima.forcefield.disable",
    };
    if (!g_menu.gameBuildSupported) {
        SetMessage("GAME BUILD CHECK FAILED - EVENT DISABLED");
        return false;
    }
    const bool allowed = std::any_of(std::begin(kAllowedEvents), std::end(kAllowedEvents), [&](const char* item) {
        return std::string(item) == eventName;
    });
    const uintptr_t address = GameAddress(kGameEventRva);
    if (!allowed || !address) {
        SetMessage("EVENT NOT ALLOWED OR GAME API UNAVAILABLE");
        return false;
    }
    if (!LocalPlayerReady()) {
        SetMessage("WAIT UNTIL YOU ARE IN THE GAME WORLD");
        return false;
    }
    using EventFunction = void(__fastcall*)(const char*, void*);
    reinterpret_cast<EventFunction>(address)(eventName, nullptr);
    SetMessage(std::string("EVENT SENT: ") + eventName);
    return true;
}

bool SetWorldOffset(float hours) {
    if (g_networkSessionActive.load(std::memory_order_relaxed)) {
        SetMessage("LOCAL MENU ONLY - LEAVE THE NETWORK SESSION FIRST");
        return false;
    }
    if (!g_menu.gameBuildSupported || hours < -24.0f || hours > 24.0f) {
        SetMessage("WORLD TIME CHANGE DISABLED OR OUT OF RANGE");
        return false;
    }
    const uintptr_t cycleAddress = GameAddress(kDayCyclePointerRva);
    const uintptr_t setTimeAddress = GameAddress(kSetDayOffsetRva);
    if (!cycleAddress || !setTimeAddress) {
        SetMessage("WORLD TIME API IS NOT AVAILABLE");
        return false;
    }
    void* dayCycle = *reinterpret_cast<void**>(cycleAddress);
    if (!dayCycle) {
        SetMessage("WORLD TIME SYSTEM IS NOT READY");
        return false;
    }
    using SetTimeFunction = void(__fastcall*)(void*, float);
    reinterpret_cast<SetTimeFunction>(setTimeAddress)(dayCycle, hours);
    SetMessage("WORLD TIME OFFSET APPLIED");
    return true;
}

bool SetWorldScale(float scale) {
    if (g_networkSessionActive.load(std::memory_order_relaxed)) {
        SetMessage("LOCAL MENU ONLY - LEAVE THE NETWORK SESSION FIRST");
        return false;
    }
    if (!g_menu.gameBuildSupported || (scale != 0.5f && scale != 1.0f && scale != 2.0f)) {
        SetMessage("WORLD TIME SCALE DISABLED OR INVALID");
        return false;
    }
    const uintptr_t cycleAddress = GameAddress(kDayCyclePointerRva);
    if (!cycleAddress) {
        SetMessage("WORLD TIME SYSTEM IS NOT AVAILABLE");
        return false;
    }
    void* dayCycle = *reinterpret_cast<void**>(cycleAddress);
    if (!dayCycle) {
        SetMessage("WORLD TIME SYSTEM IS NOT READY");
        return false;
    }
    auto* timeScale = reinterpret_cast<float*>(static_cast<uint8_t*>(dayCycle) + 0x88);
    *timeScale = scale;
    SetMessage("WORLD TIME SCALE APPLIED");
    return true;
}

bool Hit(float x, float y, float left, float top, float width, float height) {
    return x >= left && x <= left + width && y >= top && y <= top + height;
}

void ClearMenuInputQueue() {
    ui_input::Event event{};
    while (ui_input::PopEvent(&event)) {}
}

void CloseMenu() {
    g_menu.open = false;
    ui_input::SetCapture(false);
    ClearMenuInputQueue();
    if (g_gamePauseRequestedByMenu) {
        g_gamePauseRequestedByMenu = false;
        TriggerKnownEvent("ply.unpause");
    }
}

void OpenMenu() {
    ClearMenuInputQueue();
    g_menu.open = true;
    g_menu.page = 1;
    g_menu.modelFieldFocused = true;
    g_modelCatalog.Invalidate();
    SetMessage(g_menu.gameBuildSupported ? "TYPE A MODEL NAME, THEN CLICK SPAWN" : "THIS GAME BUILD IS NOT VERIFIED");
    ui_input::SetCapture(true);  // The core swallows game keyboard/mouse/controller input while the overlay is active.
    g_gamePauseRequestedByMenu = false;
    if (g_menu.gameBuildSupported && !g_networkSessionActive.load(std::memory_order_relaxed)) {
        g_gamePauseRequestedByMenu = TriggerKnownEvent("ply.pause");
        if (!g_gamePauseRequestedByMenu) SetMessage("MENU OPEN - PAUSE EVENT COULD NOT BE SENT");
    }
}

void CycleModelCategory() {
    const size_t categoryCount = static_cast<size_t>(ModelCategory::Count);
    const size_t next = (static_cast<size_t>(g_menu.modelCategory) + 1) % categoryCount;
    g_menu.modelCategory = static_cast<ModelCategory>(next);
    g_menu.suggestionOffset = 0;
    g_menu.recentIndex = -1;
    SetMessage(std::string("CATEGORY: ") + ModelCategoryName(g_menu.modelCategory) + " (NAME-BASED FILTER)");
}

void MoveSuggestionSelection(int direction) {
    const auto choices = ModelChoices();
    if (choices.empty()) return;
    const int count = static_cast<int>(choices.size());
    int index = g_menu.recentIndex;
    if (index < 0 || index >= count) index = direction > 0 ? 0 : count - 1;
    else index = (index + direction + count) % count;
    g_menu.recentIndex = index;
    g_menu.suggestionOffset = (index / 4) * 4;
    g_menu.modelName = choices[static_cast<size_t>(index)];
    g_menu.modelFieldFocused = false;
    SetMessage("CATALOG ITEM SELECTED - PRESS ENTER OR SPAWN");
}

void MoveSuggestionPage(int direction) {
    const auto choices = ModelChoices();
    if (choices.empty()) return;
    const auto current = GetModelCatalogPage(choices.size(), static_cast<size_t>(std::max(0, g_menu.suggestionOffset / 4)), 4);
    const size_t nextPage = static_cast<size_t>(std::clamp(static_cast<int>(current.index) + direction,
                                                           0, static_cast<int>(current.pageCount) - 1));
    g_menu.suggestionOffset = static_cast<int>(nextPage * 4);
    g_menu.recentIndex = -1;
    SetMessage("CATALOG PAGE " + std::to_string(nextPage + 1) + " OF " + std::to_string(current.pageCount));
}

void ProcessMenuInput() {
    ui_input::Event event{};
    while (ui_input::PopEvent(&event)) {
        if (event.type == ui_input::Event::Key) {
            if (g_menu.page == 1 && (event.code == 'A' || event.code == 'a') &&
                (GetAsyncKeyState(VK_CONTROL) & 0x8000)) {
                g_menu.modelName.clear();
                g_menu.modelFilter.clear();
                g_menu.suggestionOffset = 0;
                g_menu.recentIndex = -1;
                g_menu.modelFieldFocused = true;
                continue;
            }
            if (event.code == VK_F6) continue;  // F6 edge handling lives in RenderTick.
            if (event.code == VK_ESCAPE) {
                CloseMenu();
                break;  // Do not execute stale queued clicks after hiding the overlay.
            }
            if (event.code == VK_RETURN) {
                if (g_menu.page == 1) SpawnModel(g_menu.modelName);
                continue;
            }
            if (g_menu.page == 1 && (event.code == VK_UP || event.code == VK_DOWN)) {
                MoveSuggestionSelection(event.code == VK_DOWN ? 1 : -1);
                continue;
            }
            if (g_menu.page == 1 && (event.code == VK_PRIOR || event.code == VK_NEXT)) {
                MoveSuggestionPage(event.code == VK_NEXT ? 1 : -1);
                continue;
            }
            if (event.code == VK_BACK && g_menu.modelFieldFocused && !g_menu.modelName.empty()) {
                g_menu.recentIndex = -1;
                g_menu.modelName.pop_back();
                g_menu.modelFilter = g_menu.modelName;
                SetMessage("TYPE A MODEL NAME, THEN CLICK SPAWN");
            }
        } else if (event.type == ui_input::Event::Char && g_menu.modelFieldFocused) {
            const auto c = static_cast<unsigned char>(event.code & 0xFFu);
            if (((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') &&
                g_menu.modelName.size() < 80) {
                g_menu.recentIndex = -1;
                g_menu.modelName.push_back(static_cast<char>(c));
                g_menu.modelFilter = g_menu.modelName;
                SetMessage("TYPE A MODEL NAME, THEN CLICK SPAWN");
            }
        } else if (event.type == ui_input::Event::MouseDown && event.code == 0) {
            const float x = event.x;
            const float y = event.y;
            unsigned width = 0, height = 0;
            render::Overlay::BackbufferSize(&width, &height);
            const float panelW = std::min(650.0f, static_cast<float>(width) - 32.0f);
            const float panelH = std::min(440.0f, static_cast<float>(height) - 32.0f);
            const float left = (static_cast<float>(width) - panelW) * 0.5f;
            const float top = (static_cast<float>(height) - panelH) * 0.5f;
            if (x >= left + panelW - 52 && y >= top + 8 && y <= top + 48) {
                CloseMenu();
                break;  // Ignore any additional queued events after close.
            }
            if (y >= top + 62 && y <= top + 102 && x >= left + 20 && x <= left + panelW - 20) {
                const int page = std::clamp(static_cast<int>((x - left - 20.0f) / ((panelW - 40.0f) / 4.0f)), 0, 3);
                g_menu.page = page;
                g_menu.modelFieldFocused = page == 1;
                continue;
            }
            const float colW = (panelW - 54.0f) * 0.5f;
            const float col1 = left + 20.0f;
            const float col2 = left + 34.0f + colW;
            if (g_menu.page == 1) {
                if (Hit(x, y, left + panelW - 250, top + 104, 110, 22)) {
                    CycleModelCategory();
                } else if (Hit(x, y, left + panelW - 130, top + 104, 110, 22)) {
                    g_modelCatalog.Invalidate();
                    SetMessage("MODEL VIEW REFRESHED - CATALOG GROWS AS GAME LOADS RESOURCES");
                } else if (Hit(x, y, left + panelW - 166, top + 178, 68, 20)) {
                    MoveSuggestionPage(-1);
                } else if (Hit(x, y, left + panelW - 90, top + 178, 72, 20)) {
                    MoveSuggestionPage(1);
                } else if (Hit(x, y, left + 18, top + 130, panelW - 36, 42)) {
                    g_menu.modelFieldFocused = true;
                    g_menu.recentIndex = -1;
                    if (g_menu.modelName == "glowstick_yellow") g_menu.modelName.clear();
                    g_menu.modelFilter = g_menu.modelName;
                } else if (Hit(x, y, left + 18, top + 202, panelW - 36, 108)) {
                    const auto choices = ModelChoices();
                    const float relativeY = y - (top + 202);
                    const int row = static_cast<int>(relativeY / 28.0f);
                    const float rowY = relativeY - static_cast<float>(row) * 28.0f;
                    const size_t index = static_cast<size_t>(std::max(0, g_menu.suggestionOffset + row));
                    if (row >= 0 && row < 4 && rowY <= 24.0f && index < choices.size()) {
                        g_menu.recentIndex = static_cast<int>(index);
                        g_menu.modelName = choices[index];
                        g_menu.modelFieldFocused = false;
                        SetMessage("CATALOG ITEM SELECTED - CLICK SPAWN");
                    }
                } else if (Hit(x, y, left + 18, top + 326, 210, 48)) {
                    SpawnModel(g_menu.modelName);
                }
            } else if (g_menu.page == 0) {
                if (Hit(x, y, col1, top + 140, colW, 44)) TriggerKnownEvent("ply.invulnerable");
                else if (Hit(x, y, col2, top + 140, colW, 44)) TriggerKnownEvent("ply.vulnerable");
                else if (Hit(x, y, col1, top + 196, colW, 44)) TriggerKnownEvent("ply.unlimitedammo.enable");
                else if (Hit(x, y, col2, top + 196, colW, 44)) TriggerKnownEvent("ply.unlimitedammo.disable");
                else if (Hit(x, y, col1, top + 252, colW, 44)) TriggerKnownEvent("ply.ammo.givemax");
                else if (Hit(x, y, col2, top + 252, colW, 44)) TriggerKnownEvent("ply.bavarium.upgrade.enable");
                else if (Hit(x, y, col1, top + 308, colW, 44)) TriggerKnownEvent("ply.bavarium.upgrade.disable");
                else if (Hit(x, y, col2, top + 308, colW, 44)) TriggerKnownEvent("ply.lacrima.forcefield.enable");
                else if (Hit(x, y, col1, top + 362, colW, 30)) TriggerKnownEvent("ply.lacrima.forcefield.disable");
            } else if (g_menu.page == 2) {
                if (Hit(x, y, col1, top + 140, colW, 44)) SetWorldOffset(-6.0f);
                else if (Hit(x, y, col2, top + 140, colW, 44)) SetWorldOffset(0.0f);
                else if (Hit(x, y, col1, top + 196, colW, 44)) SetWorldOffset(6.0f);
                else if (Hit(x, y, col2, top + 196, colW, 44)) SetWorldScale(0.5f);
                else if (Hit(x, y, col1, top + 252, colW, 44)) SetWorldScale(1.0f);
                else if (Hit(x, y, col2, top + 252, colW, 44)) SetWorldScale(2.0f);
            }
        }
    }
}

void DrawMenu(render::DrawList& list, float width, float height) {
    if (!g_menu.open) return;
    const float panelW = std::min(650.0f, width - 32.0f);
    const float panelH = std::min(440.0f, height - 32.0f);
    const float left = (width - panelW) * 0.5f;
    const float top = (height - panelH) * 0.5f;

    list.Rect(left - 5, top - 5, panelW + 10, panelH + 10, 0x99000000);
    list.Rect(left, top, panelW, panelH, 0xF0182028);
    list.RectH(left, top, panelW, 5, 0xFFFFB846, 0xFFED6A36);
    list.Rect(left, top + 5, panelW, 57, 0xF0202A33);
    list.Text(left + 22, top + 17, "MEDICI  /  LOCAL MOD MENU", 22, 0xFFFFC45E);
    const bool networkSession = g_networkSessionActive.load(std::memory_order_relaxed);
    const char* safetyStatus = networkSession
        ? "NETWORK SESSION ACTIVE - GAME ACTIONS LOCKED"
        : (g_menu.gameBuildSupported
            ? "OFFLINE ONLY - BUILD MARKER MATCHED; ACTIONS EXPERIMENTAL"
            : "BUILD NOT VERIFIED - GAME ACTIONS LOCKED");
    list.Text(left + 24, top + 43, safetyStatus, 10,
              networkSession || !g_menu.gameBuildSupported ? 0xFFFF8D7A : 0xFFCFD6DA);
    list.Text(left + panelW - 42, top + 15, "X", 24, 0xFFE5E9EC);

    const float tabY = top + 62;
    const float tabW = (panelW - 40.0f) / 4.0f;
    const char* tabs[] = {"PLAYER", "SPAWN", "WORLD", "UNLOCKS"};
    for (int i = 0; i < 4; ++i) {
        const float x = left + 20.0f + tabW * i;
        const bool active = g_menu.page == i;
        list.Rect(x, tabY, tabW - 4, 38, active ? 0xFF77502A : 0xFF2D3942);
        list.Text(x + 14, tabY + 11, tabs[i], 14, active ? 0xFFFFD58A : 0xFFCFD6DA);
    }

    if (g_menu.page == 1) {
        list.Text(left + 22, top + 112, "MODEL NAME", 13, 0xFFE5B35C);
        list.Rect(left + panelW - 250, top + 104, 110, 22, 0xFF35444D);
        list.Text(left + panelW - 242, top + 110,
                  std::string("CATEGORY: ") + ModelCategoryName(g_menu.modelCategory), 9, 0xFFF1F3F4);
        list.Rect(left + panelW - 130, top + 104, 110, 22, 0xFF35444D);
        list.Text(left + panelW - 122, top + 110, "REFRESH VIEW", 10, 0xFFF1F3F4);
        list.Rect(left + 18, top + 130, panelW - 36, 42, g_menu.modelFieldFocused ? 0xFFB78138 : 0xFF3D4951);
        list.Rect(left + 20, top + 132, panelW - 40, 38, 0xFF0E141A);
        list.Text(left + 30, top + 142, g_menu.modelName.empty() ? "type a model name..." : g_menu.modelName, 16, 0xFFF3F4F5);
        const auto choices = ModelChoices();
        const auto currentPage = GetModelCatalogPage(choices.size(),
            static_cast<size_t>(std::max(0, g_menu.suggestionOffset / 4)), 4);
        const size_t page = currentPage.index;
        const size_t pageCount = currentPage.pageCount;
        g_menu.suggestionOffset = static_cast<int>(currentPage.offset);
        const std::string catalogLabel = g_modelCatalogHookInstalled
            ? "CATALOG " + std::to_string(ModelCatalogCount()) + " | " + std::to_string(choices.size()) +
                  " MATCHES | PAGE " + std::to_string(page + 1) + "/" + std::to_string(pageCount)
            : "CATALOG HOOK OFF | MANUAL / RECENTS";
        list.Text(left + 22, top + 181, catalogLabel, 11, 0xFFE5B35C);
        list.Rect(left + panelW - 166, top + 178, 68, 20, page == 0 ? 0xFF263139 : 0xFF35444D);
        list.Text(left + panelW - 158, top + 183, "< PREV", 10, page == 0 ? 0xFF899399 : 0xFFF1F3F4);
        list.Rect(left + panelW - 90, top + 178, 72, 20, page + 1 >= pageCount ? 0xFF263139 : 0xFF35444D);
        list.Text(left + panelW - 82, top + 183, "NEXT >", 10, page + 1 >= pageCount ? 0xFF899399 : 0xFFF1F3F4);
        if (choices.empty()) list.Text(left + 30, top + 211, "No matches; custom model names can still be spawned.", 12, 0xFFCFD6DA);
        for (size_t row = 0; row < 4; ++row) {
            const size_t index = page * 4 + row;
            if (index >= choices.size()) break;
            const float rowY = top + 202.0f + static_cast<float>(row) * 28.0f;
            const bool selected = !g_menu.modelFieldFocused && choices[index] == g_menu.modelName;
            list.Rect(left + 18, rowY, panelW - 36, 24, selected ? 0xFF594323 : 0xFF27333C);
            list.Text(left + 30, rowY + 5, choices[index], 12, 0xFFD6DDE1);
        }
        list.Text(left + 22, top + 310, "Categories use name keywords; unknown assets stay in ALL. Up/Down select; PgUp/PgDn browse.", 9, 0xFFCFD6DA);
        list.Rect(left + 18, top + 326, 210, 48, 0xFFB77A2F);
        list.Text(left + 37, top + 342, "SPAWN SELECTED", 15, 0xFFFFFFFF);
    } else if (g_menu.page == 0) {
        const float colW = (panelW - 54.0f) * 0.5f;
        const float col1 = left + 20.0f;
        const float col2 = left + 34.0f + colW;
        list.Text(left + 22, top + 116, "PLAYER ACTIONS", 14, 0xFFE5B35C);
        list.Rect(col1, top + 140, colW, 44, 0xFF35444D);
        list.Text(col1 + 12, top + 153, "INVULNERABILITY ON", 12, 0xFFF1F3F4);
        list.Rect(col2, top + 140, colW, 44, 0xFF35444D);
        list.Text(col2 + 12, top + 153, "INVULNERABILITY OFF", 12, 0xFFF1F3F4);
        list.Rect(col1, top + 196, colW, 44, 0xFF35444D);
        list.Text(col1 + 12, top + 209, "UNLIMITED AMMO ON", 12, 0xFFF1F3F4);
        list.Rect(col2, top + 196, colW, 44, 0xFF35444D);
        list.Text(col2 + 12, top + 209, "UNLIMITED AMMO OFF", 12, 0xFFF1F3F4);
        list.Rect(col1, top + 252, colW, 44, 0xFF35444D);
        list.Text(col1 + 12, top + 265, "REFILL AMMO", 12, 0xFFF1F3F4);
        list.Rect(col2, top + 252, colW, 44, 0xFF35444D);
        list.Text(col2 + 12, top + 265, "BAVARIUM UPGRADE ON", 12, 0xFFF1F3F4);
        list.Rect(col1, top + 308, colW, 44, 0xFF35444D);
        list.Text(col1 + 12, top + 321, "BAVARIUM UPGRADE OFF", 12, 0xFFF1F3F4);
        list.Rect(col2, top + 308, colW, 44, 0xFF35444D);
        list.Text(col2 + 12, top + 321, "LACRIMA FIELD ON", 12, 0xFFF1F3F4);
        list.Rect(col1, top + 362, colW, 30, 0xFF35444D);
        list.Text(col1 + 12, top + 370, "LACRIMA FIELD OFF", 11, 0xFFF1F3F4);
    } else if (g_menu.page == 2) {
        const float colW = (panelW - 54.0f) * 0.5f;
        const float col1 = left + 20.0f;
        const float col2 = left + 34.0f + colW;
        list.Text(left + 22, top + 116, "WORLD TIME CONTROLS", 14, 0xFFE5B35C);
        const char* labels[] = {"TIME OFFSET -6H", "TIME OFFSET 0H", "TIME OFFSET +6H", "SLOW CLOCK 0.5X", "NORMAL CLOCK 1X", "FAST CLOCK 2X"};
        const float rows[] = {140.0f, 140.0f, 196.0f, 196.0f, 252.0f, 252.0f};
        const float cols[] = {col1, col2, col1, col2, col1, col2};
        for (int i = 0; i < 6; ++i) {
            list.Rect(cols[i], top + rows[i], colW, 44, 0xFF35444D);
            list.Text(cols[i] + 12, top + rows[i] + 13, labels[i], 12, 0xFFF1F3F4);
        }
        list.Text(left + 22, top + 312, "Time controls use the build-specific game API.", 12, 0xFFCFD6DA);
    } else {
        list.Text(left + 22, top + 130, "CAMPAIGN UNLOCKS", 16, 0xFFFF987E);
        list.Text(left + 22, top + 164, "Permanent item, vehicle and mission unlock flags are", 14, 0xFFCFD6DA);
        list.Text(left + 22, top + 186, "not mapped. Spawning a model is session-only and does", 14, 0xFFCFD6DA);
        list.Text(left + 22, top + 208, "not unlock it in your campaign save.", 14, 0xFFCFD6DA);
    }

    list.Rect(left + 18, top + panelH - 18, panelW - 36, 1, 0xFF3C4850);
    list.Text(left + 22, top + panelH - 42, GetMessage(), 11, g_menu.gameBuildSupported ? 0xFFE4E9EC : 0xFFFF8D7A);
    list.Text(left + panelW - 212, top + panelH - 42, "F6 MENU  /  ESC CLOSE", 10, 0xFFABB5BA);
}

class MediciModule final : public GameModule {
public:
    void Init(const std::wstring&, const std::string&) override {
        LoadRecentModels();
        const uintptr_t marker = GameAddress(kBuildMarkerRva);
        if (marker && *reinterpret_cast<const uint32_t*>(marker) == kExpectedBuildMarker) {
            g_menu.gameBuildSupported = true;
            MC_LOG_INFO("JC3 local menu: build marker matched; named model spawning enabled");
            g_modelCatalogHookInstalled = InstallModelCatalogHook();
            if (g_modelCatalogHookInstalled)
                MC_LOG_INFO("JC3 local menu: model catalog hook installed");
            else
                MC_LOG_WARN("JC3 local menu: catalog hook unavailable; manual model names remain enabled");
        } else {
            g_menu.gameBuildSupported = false;
            MC_LOG_WARN("JC3 local menu: build marker did not match; game-specific actions disabled");
        }
    }

    void RenderTick(float) override {
        const bool f6Down = (GetAsyncKeyState(VK_F6) & 0x8000) != 0;
        if (g_networkSessionActive.load(std::memory_order_relaxed)) {
            if (g_menu.open) CloseMenu();
            g_menu.previousF6Down = f6Down;
            return;
        }
        if (f6Down && !g_menu.previousF6Down) {
            if (g_menu.open) CloseMenu();
            else OpenMenu();
        }
        g_menu.previousF6Down = f6Down;
        if (g_menu.open) ProcessMenuInput();
    }

    void OnSessionStart(net::Session&) override {
        if (g_menu.open) CloseMenu();  // release local pause before the network-session guard is enabled
        g_networkSessionActive.store(true, std::memory_order_relaxed);
    }
    void OnSessionEnd() override { g_networkSessionActive.store(false, std::memory_order_relaxed); }
    void OnPlayerLeft(net::PlayerId) override {}
    void SessionTick(float) override {}

    void DrawHud(render::DrawList& list, float width, float height) override {
        DrawMenu(list, width, height);
    }
};

MediciModule g_module;

}  // namespace

GameModule& GetGameModule() { return g_module; }

}  // namespace mc
