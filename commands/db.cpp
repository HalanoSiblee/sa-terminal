#include "cmd.h"
using namespace cmd;
namespace {
    void CmdDb(const Args & a) {
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        CPlayerInfo & info = CWorld::Players[CWorld::PlayerInFocus];
        CCheat::DrivebyCheat();
    }
    void SuggestDb(const std::string & rest, size_t sp, SuggestResult & r) {
        if (rest.find(' ') == std::string::npos && std::string_view("n").starts_with(rest))r.items.push_back( {
            "n", "next drive-by weapon"
        });
        r.completable = true;
        (void)sp;
    }
}

SA_COMMAND("db", CmdDb, "[n]", SuggestDb);
