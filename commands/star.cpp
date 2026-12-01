#include "cmd.h"
using namespace cmd;
namespace {
    int gLockLevel = -1;
    bool gLockTickAdded = false;
    template < class W > int LevelOf(W * w) {
        if constexpr(requires {
            w->m_nWantedLevel;
        })return (int)w->m_nWantedLevel;
        else if constexpr(requires {
            w->GetWantedLevel();
        })return (int)w->GetWantedLevel();
        else return -1;
    }
    void LockTick() {
        if (gLockLevel < 0)return;
        CWanted * w = FindPlayerWanted();
        if (w && LevelOf(w) != gLockLevel)w->SetWantedLevel(gLockLevel);
    }
    void StarLock(const Args & a, bool off) {
        if (off || (a.Has(2) && Norm(a[2]) == "off")) {
            gLockLevel = -1;
            Ok("wanted level unlocked");
            return;
        }
        CWanted * w = FindPlayerWanted();
        if (!w) {
            Err("error: player not found");
            return;
        }
        int level = -1;
        if (a.Has(2)) {
            if (!ParseInt(a[2], level) || level < 0 || level > 6) {
                Usage("star lock [0-6 | off]");
                return;
            }
            w->SetWantedLevel(level);
        } else {
            level = LevelOf(w);
            if (level < 0) {
                Err("error: can't read the current level in this SDK build, use: star lock <0-6>");
                return;
            }
        }
        gLockLevel = level;
        if (!gLockTickAdded) {
            Events::gameProcessEvent.Add(LockTick);
            gLockTickAdded = true;
        }
        Ok("wanted level locked at " + std::to_string(level));
    }
    void SuggestStar(const std::string & rest, size_t, SuggestResult & r) {
        if (rest.find(' ') != std::string::npos)return;
        const std::string pre = ToLower(rest);
        if (std::string_view("lock").starts_with(pre))r.items.push_back( {
            "lock", "[0-6 | off]  hold the wanted level"
        });
        if (std::string_view("unlock").starts_with(pre))r.items.push_back( {
            "unlock", "release the lock"
        });
        r.completable = true;
    }
    void CmdStar(const Args & a) {
        if (a.Has(1)) {
            const std::string sub = Norm(a[1]);
            if (sub == "lock" || sub == "unlock") {
                StarLock(a, sub == "unlock");
                return;
            }
        }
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

SA_COMMAND("star", CmdStar, "<0-6 | -1 = aezakmi | lock [0-6] | unlock>", SuggestStar);
