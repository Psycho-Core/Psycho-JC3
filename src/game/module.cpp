// First-stage JC3 game module. The shared co-op core can launch and establish a session, but no JC3 world hooks are
// installed yet. Keeping this module inert is intentional: stale game offsets must never run against a new build.
#include "mc/game_module.h"

#include "core/log.h"

namespace mc {
namespace {

class MediciModule final : public GameModule {
public:
    void Init(const std::wstring&, const std::string&) override {
        MC_LOG_WARN("JC3 compatibility fingerprint matched; campaign hooks are not implemented in this prototype");
    }

    void RenderTick(float) override {}

    void OnSessionStart(net::Session&) override {
        MC_LOG_WARN("co-op transport connected; no campaign/player state is synchronized yet");
    }

    void OnSessionEnd() override {}
    void OnPlayerLeft(net::PlayerId) override {}
    void SessionTick(float) override {}
};

MediciModule g_module;

}  // namespace

GameModule& GetGameModule() { return g_module; }

}  // namespace mc
