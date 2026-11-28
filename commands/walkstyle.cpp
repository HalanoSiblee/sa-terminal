#include "cmd.h"
using namespace cmd;
namespace {
    struct WalkDef {
        std::string_view name;
        unsigned id;
    };
    constexpr WalkDef kWalkGroups[] = {
        {
            "player", 54
        }, {
            "man", 118
        }, {
            "shuffle", 119
        }, {
            "oldman", 120
        }, {
            "gang1", 121
        }, {
            "gang2", 122
        }, {
            "oldfatman", 123
        }, {
            "fatman", 124
        }, {
            "jogger", 125
        }, {
            "drunkman", 126
        }, {
            "blindman", 127
        }, {
            "woman", 129
        }, {
            "shopping", 130
        }, {
            "busywoman", 131
        }, {
            "sexywoman", 132
        }, {
            "pro", 133
        }, {
            "oldwoman", 134
        }, {
            "fatwoman", 135
        }, {
            "jogwoman", 136
        }, {
            "oldfatwoman", 137
        },
    };
    unsigned gForcedWalk = 0;
    bool gWalkHooked = false;
    void __fastcall HookProcessAnimGroups(CPlayerPed * self, void * ) {
        if (gForcedWalk && self == FindPlayerPed(0)) {
            if (self->m_nAnimGroup != gForcedWalk) {
                self->m_nAnimGroup = gForcedWalk;
                self->ReApplyMoveAnims();
            }
            return;
        }
        self->ProcessAnimGroups();
    }
    void CmdWalkStyle(const Args & a) {
        static size_t idx = 0;
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        if (!p->m_pRwClump) {
            Err("error: player not ready");
            return;
        }
        const WalkDef * def = nullptr;
        bool reset = false;
        if (a.Has(1)) {
            const std::string g = ToLower(a[1]);
            if (g == "off" || g == "reset")reset = true;
            else for (const WalkDef & w : kWalkGroups)if (w.name == g) {
                def = &w;
                break;
            }
            if (!reset && !def) {
                Err("error: unknown walkstyle '" + g + "' (press Tab after 'ws ' to list)");
                return;
            }
        } else {
            idx = (idx + 1) % std::size(kWalkGroups);
            def = &kWalkGroups[idx];
        }
        if (reset || def->id == 54) {
            gForcedWalk = 0;
            p->m_nAnimGroup = 54;
            ReapplyMoveAnims( *p);
            Ok("walkstyle -> default");
            return;
        }
        gForcedWalk = def->id;
        p->m_nAnimGroup = def->id;
        ReapplyMoveAnims( *p);
        Ok("walkstyle -> " + std::string(def->name) + (gWalkHooked ? " (move to see it)" : "   [!] hook not installed: the game may switch it back (weapon change / standing)"));
    }
    void SuggestWalk(const std::string & rest, size_t sp, SuggestResult & r) {
        if (rest.find(' ') == std::string::npos) {
            const std::string pre = ToLower(rest);
            for (const WalkDef & w : kWalkGroups)if (w.name.starts_with(pre))r.items.push_back( {
                std::string(w.name), w.id == 54 ? "default" : ""
            });
            if (std::string_view("off").starts_with(pre))r.items.push_back( {
                "off", "back to default"
            });
            r.completable = true;
        }
        (void)sp;
    }
}

bool InstallWalkHook() {
    constexpr uintptr_t kTarget = 0x6098F0, kBegin = 0x401000, kEnd = 0x857000;
    int found = 0;
    for (uintptr_t a = kBegin; a + 5 <= kEnd; ++a) {
        if ( *reinterpret_cast<const unsigned char * >(a) != 0xE8)continue;
        const int rel = *reinterpret_cast<const int * >(a + 1);
        if ((uintptr_t)(a + 5 + (uintptr_t)(intptr_t)rel) != kTarget)continue;
        patch::RedirectCall((unsigned int)a, reinterpret_cast<void * >( &HookProcessAnimGroups));
        ++found;
    }
    gWalkHooked = found > 0;
    return gWalkHooked;
}

SA_COMMAND("walkstyle", CmdWalkStyle, "[group]   (no group = cycle)", SuggestWalk);
SA_ALIAS("ws", CmdWalkStyle, "[group]   (no group = cycle)", SuggestWalk);
