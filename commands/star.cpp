#include "cmd.h"
using namespace cmd;
namespace {
    void CmdStar(const Args & a) {
        int level;
        if (!ParseInt(a[1], level)) {
            Usage("star <0-6> (or -1 for Aezakmi)");
            return;
        }
        CWanted * wanted = FindPlayerWanted();
        if (!wanted) {
            Err("error: player not found");
            return;
        }
        if (level == -1) {
            wanted->CheatWantedLevel(0);
            Ok("Aezakmi activated");
            return;
        }
        level = std::clamp(level, 0, 6);
        wanted->SetWantedLevel(level);
        Ok("wanted level -> " + std::to_string(level));
    }
}

SA_COMMAND("star", CmdStar, "<0-6 | -1 = aezakmi>", nullptr);
