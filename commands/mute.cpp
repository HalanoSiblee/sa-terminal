#include "cmd.h"
using namespace cmd;
namespace {
    void CmdMute(const Args & ) {
        CPlayerPed * p = FindPlayerPed(0);
        if (!p) {
            Err("error: player not found");
            return;
        }
        const bool wantMuted = !gMuted;
        if (!SetPedSpeech( *p, !wantMuted)) {
            Err("error: ped speech API not available in this SDK build");
            return;
        }
        gMuted = wantMuted;
        Ok(std::string("player muted: ") + (gMuted ? "ON" : "OFF"));
    }
}

SA_COMMAND("mute", CmdMute, "   (toggle player voice)", nullptr);
