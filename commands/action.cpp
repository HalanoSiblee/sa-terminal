#include "cmd.h"
using namespace cmd;
namespace {
    struct ActionDef {
        const char *name;
        const char *block;
        const char *anim;
        bool loop;
        bool freeze;
        const char *desc;
    };
    constexpr ActionDef kActions[] = {
        {
            "sit", "PED", "SEAT_idle", true, false, "sit on a chair"
        }, {
            "sitground", "BEACH", "ParkSit_M_loop", true, false, "sit on the ground"
        }, {
            "sleep", "INT_HOUSE", "BED_Loop_L", true, false, "lie in bed"
        }, {
            "beach", "BEACH", "Lay_Bac_Loop", true, false, "sunbathe on your back"
        }, {
            "wave", "ON_LOOKERS", "wave_loop", true, false, "wave"
        }, {
            "taichi", "PARK", "Tai_Chi_Loop", true, false, "tai chi"
        }, {
            "handsup", "PED", "handsup", false, true, "hands up"
        }, {
            "cower", "PED", "cower", false, true, "cower in fear"
        }, {
            "chat", "PED", "IDLE_chat", true, false, "talk"
        }, {
            "tired", "PED", "IDLE_tired", true, false, "tired idle"
        }, {
            "phone", "PED", "phone_talk", true, false, "talk on the phone"
        }, {
            "smoke", "SMOKING", "M_smklean_loop", true, false, "lean and smoke"
        }, {
            "lean", "GANGS", "leanIDLE", true, false, "lean on a wall"
        }, {
            "dance", "DANCING", "dnce_M_a", true, false, "dance"
        }, {
            "stretch", "PLAYIDLES", "stretch", false, false, "stretch"
        }, {
            "shoulder", "PLAYIDLES", "shldr", false, false, "shoulder roll"
        }, {
            "riot", "RIOT", "RIOT_ANGRY", true, false, "angry crowd"
        }, {
            "chant", "RIOT", "RIOT_chant", true, false, "chant"
        }, {
            "smoke", "SMOKING", "M_smklean_loop", true, false, "lean and smoke"
        }, {
            "drink", "BAR", "dnk_std_loop", true, false, "drink at a bar"
        },
    };
    template < class M > bool AnimExists(const char *block, const char *name) {
        if constexpr(requires {
            M::GetAnimation(name, M::GetAnimationBlock(block));
        }) {
            auto *b = M::GetAnimationBlock(block);
            return b && M::GetAnimation(name, b) != nullptr;
        } else {
            return true;
        }
    }
    void StartAction(CPlayerPed * p, const ActionDef & a) {
        if (!AnimExists<CAnimManager>(a.block, a.anim)) {
            Err(std::string("error: animation '") + a.anim + "' not found in block " + a.block);
            return;
        }
        Command<Commands::TASK_PLAY_ANIM>(CPools::GetPedRef(p), a.anim, a.block, 4.0f, 1, 0, 0, 0, -1);
        Command<Commands::REMOVE_ANIMATION>(a.block);
        gActionActive = true;
        Ok(std::string("action -> ") + a.name + "   (move, or 'action stop', to end)");
    }
    void CmdAction(const Args & a) {
        if (!a.Has(1)) {
            Usage("action <name|stop>");
            return;
        }
        std::string name = ToLower(a[1]);
        if (name == "stop") {
            if (CPlayerPed * sp = FindPlayerPed(0))Command<Commands::CLEAR_CHAR_TASKS>(CPools::GetPedRef(sp));
            gActionActive = false;
            Ok("action stopped");
            return;
        }
        const ActionDef * def = nullptr;
        for (const auto &act : kActions)if (name == act.name) {
            def = &act;
            break;
        }
        if (!def) {
            Err("unknown action — run 'action' with no args to list");
            return;
        }
        if (!RequirePlayer())return;
        Command<Commands::REQUEST_ANIMATION>(def->block);
        Job j;
        j.kind = JobKind::Action;
        j.ammo = (int)(def - kActions);
        j.label = std::string("animation block ") + def->block;
        ArmJob(std::move(j), 5000);
        ProcessJobs();
        AnnounceLoading();
    }
    void SuggestAction(const std::string & rest, size_t sp, SuggestResult & r) {
        if (rest.find(' ') == std::string::npos) {
            const std::string pre = ToLower(rest);
            for (const auto &d : kActions)if (std::string_view(d.name).starts_with(pre))r.items.push_back( {
                d.name, d.desc
            });
            if (std::string_view("stop").starts_with(pre))r.items.push_back( {
                "stop", "end the animation"
            });
            r.completable = true;
        }
        (void)sp;
    }
}

bool gActionActive = false;
void ProcessActionWatch() {
    if (gOpen)return;
    CPlayerPed * p = FindPlayerPed(0);
    if (!p || p->m_fHealth <= 0.0f || FindPlayerVehicle( -1, false)) {
        gActionActive = false;
        return;
    }
    const CPad * pad = CPad::GetPad(0);
    if (std::abs((int)pad->NewState.LeftStickX) > 40 || std::abs((int)pad->NewState.LeftStickY) > 40) {
        Command<Commands::CLEAR_CHAR_TASKS>(CPools::GetPedRef(p));
        gActionActive = false;
    }
}

namespace cmd {
    bool ActionBlockLoaded(int idx) {
        return Command<Commands::HAS_ANIMATION_LOADED>(kActions[idx].block);
    }
    void ActionPlay(CPlayerPed * p, int idx) {
        StartAction(p, kActions[idx]);
    }
}

SA_COMMAND("action", CmdAction, "<name | stop>", SuggestAction);
