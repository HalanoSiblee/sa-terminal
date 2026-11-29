#include "cmd.h"
#include "CTheScripts.h"
using namespace cmd;
namespace {
    template < class T = CTheScripts > int OnMissionState() {
        if constexpr(requires {
            T::IsPlayerOnAMission();
        })return T::IsPlayerOnAMission() ? 1 : 0;
        else if constexpr(requires {
            T::ScriptSpace; T::OnAMissionFlag;
        }) {
            int v = 0;
            std::memcpy( &v, &T::ScriptSpace[T::OnAMissionFlag], sizeof(v));
            return v != 0 ? 1 : 0;
        } else return -1;
    }
    template < class W > int WantedLevelOf(W * w) {
        if constexpr(requires {
            w->m_nWantedLevel;
        })return w ? (int)w->m_nWantedLevel : 0;
        else return 0;
    }
    template < class P > bool PedBusy(const P & p) {
        if constexpr(requires {
            p.m_nPedState;
        }) {
            const int s = (int)p.m_nPedState;
            if (s == (int)PEDSTATE_DEAD || s == (int)PEDSTATE_DIE || s == (int)PEDSTATE_ARRESTED)return true;
        }
        return false;
    }
    void CmdSaveGame(const Args & ) {
        static ULONGLONG lastTry = 0;
        const ULONGLONG now = GetTickCount64();
        if (lastTry && now - lastTry < 3000) {
            Err("error: save menu was just requested, wait a moment");
            return;
        }
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        const int mission = OnMissionState();
        if (mission == 1) {
            Err("error: you are on a mission - finish or fail it before saving");
            return;
        }
        if (mission < 0) {
            Err("error: can't verify the mission state in this SDK build, refusing to save");
            return;
        }
        if (WantedLevelOf(FindPlayerWanted()) > 0) {
            Err("error: lose your wanted level first");
            return;
        }
        if (PedBusy( *p)) {
            Err("error: player is busy (dying / arrested) - try again in a moment");
            return;
        }
        if (gJobActive) {
            Err("error: wait for the current loading job to finish");
            return;
        }
        lastTry = now;
        Command<Commands::ACTIVATE_SAVE_MENU>();
        Ok("save menu opened");
    }
}

SA_COMMAND("savegame", CmdSaveGame, "   (opens the save menu when it is safe)", nullptr);