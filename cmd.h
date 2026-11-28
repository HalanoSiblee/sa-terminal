// cmd.h - shared API for every file in commands/.
//
// HOW TO ADD A COMMAND
//   1. Create commands/<name>.cpp   (the Makefile compiles commands/*.cpp automatically)
//   2. Write it like this:
//
//        #include "cmd.h"
//        using namespace cmd;
//        namespace {
//            void CmdHello(const Args & a) { Ok("hello"); }
//        }
//        SA_COMMAND("hello", CmdHello, "[name]", nullptr);
//
//   - the last argument is an optional Tab-completion callback (see SuggestFn below)
//   - SA_ALIAS(...) registers a second name for the same handler
//   - the command shows up in Tab completion and in 'help' on its own.
#pragma once
#include "terminal.h"
#include "CPools.h"
#include "extensions/ScriptCommands.h"
#include <string_view>
#include <vector>
#include <algorithm>
#include <span>
#include <type_traits>

namespace cmd {
    inline constexpr int kMaxModels = 20000;
    inline constexpr int kFirstVehicle = 400, kLastVehicle = 611;
    inline constexpr int kMaxWeaponId = 46;
    inline constexpr int kWeatherCount = 23;
    inline constexpr int kMaxCarColour = 126;
    inline constexpr float kWorldLimit = 3000.0f;
    inline constexpr int kSpecialBaseId = 290;
    inline constexpr int kSpecialSlot = 9;

    struct Args {
        std::string_view v[6];
        size_t n = 0;
        std::string_view operator[](size_t i)const {
            return i < n ? v[i] : std::string_view {
            };
        }
        bool Has(size_t i)const {
            return i < n;
        }
    };
    Args Tokenize(std::string_view s);
    void Err(const std::string & m);
    void Ok(const std::string & m);
    void Usage(const char *u);
    bool GameBusy();
    enum : unsigned {
        kAllowVehicle = 1, kAllowDead = 2
    };
    CPlayerPed * RequirePlayer(unsigned flags = 0);
    CVehicle * RequireVehicle();
    bool HasModelInfo(int id);
    bool ModelLoaded(int id);
    enum class JobKind : unsigned char {
        None, Ped, Skin, Weapon, Vehicle, Action
    };
    struct Job {
        JobKind kind = JobKind::None;
        int model = -1;
        int wait[3] = {
            -1, -1, -1
        };
        int nWait = 0;
        eWeaponType weapon = WEAPONTYPE_UNARMED;
        int ammo = 0;
        std::string label;
        ULONGLONG deadline = 0;
    };
    void ArmJob(Job && j, unsigned timeoutMs);
    void AnnounceLoading();
    bool AllLoaded(const int *ids, int n);
    int RequestWeaponModels(eWeaponType type, int out[3]);
    void SwapPlayerModel(CPlayerPed * p, int newId);
    std::string Norm(std::string_view s);
    template < class T > int GetActiveWeaponSlot(const T & p) {
        if constexpr(requires {
            p.m_nActiveWeaponSlot;
        })return (int)p.m_nActiveWeaponSlot;
        else if constexpr(requires {
            p.m_nCurrentWeapon;
        })return (int)p.m_nCurrentWeapon;
        else {
            // This SDK exposes neither member (it used to return -1 here, which broke
            // 'drop' and the weapon restore in SwapPlayerModel): derive the slot from the
            // weapon the game says the ped is holding.
            int type = 0;
            Command<Commands::GET_CURRENT_CHAR_WEAPON>(CPools::GetPedRef(const_cast<T * >( &p)), &type);
            if (type == 0)return 0;
            for (int i = 0; i < 13; ++i)if ((int)p.m_aWeapons[i].m_eWeaponType == type)return i;
            return -1;
        }
    }
    template < class T > void ReapplyMoveAnims(T & p) {
        if constexpr(requires {
            p.ReApplyMoveAnims();
        })p.ReApplyMoveAnims();
        else if constexpr(requires {
            p.ReapplyMoveAnims();
        })p.ReapplyMoveAnims();
        else if constexpr(requires {
            p.SetMoveAnim();
        })p.SetMoveAnim();
    }

    // ---- weapon table (commands/weapondata.cpp) ----
    struct WeaponDef {
        const char *name;
        int id;
    };
    std::span < const WeaponDef > WeaponTable();
    int ResolveWeaponName(std::string_view raw);
    bool IsValidWeaponId(int id);
    // ---- animation hooks used by the job system (commands/action.cpp) ----
    bool ActionBlockLoaded(int idx);
    void ActionPlay(CPlayerPed * p, int idx);
    // ---- player voice / mute (shared by changeme and mute) ----
    inline bool gMuted = false;
    template < class T > auto & Deref(T & v) {
        if constexpr(std::is_pointer_v < T > )return *v;
        else return v;
    }
    template < class S, class E > bool InitSpeech(S & sp, E * ent) {
        if constexpr(requires {
            sp.Initialise(ent);
        }) {
            sp.Initialise(ent);
            return true;
        } else return false;
    }
    template < class S > bool SetSpeech(S & sp, bool enabled) {
        bool ok = false;
        if (enabled) {
            if constexpr(requires {
                sp.EnablePedSpeech();
            }) {
                sp.EnablePedSpeech();
                ok = true;
            }
            return ok;
        }
        if constexpr(requires {
            sp.StopCurrentSpeech();
        })sp.StopCurrentSpeech();
        if constexpr(requires {
            sp.DisablePedSpeech((short)0);
        }) {
            sp.DisablePedSpeech((short)0);
            ok = true;
        } else if constexpr(requires {
            sp.DisablePedSpeech();
        }) {
            sp.DisablePedSpeech();
            ok = true;
        }
        return ok;
    }
    template < class P > bool SetPedSpeech(P & p, bool enabled) {
        if constexpr(requires {
            SetSpeech(Deref(p.m_pedSpeech), enabled);
        })return SetSpeech(Deref(p.m_pedSpeech), enabled);
        else if constexpr(requires {
            SetSpeech(Deref(p.m_pPedSpeech), enabled);
        })return SetSpeech(Deref(p.m_pPedSpeech), enabled);
        else return SetSpeech(p, enabled);
    }
    template < class P > bool InitPedSpeech(P & p) {
        if constexpr(requires {
            InitSpeech(Deref(p.m_pedSpeech), &p);
        })return InitSpeech(Deref(p.m_pedSpeech), &p);
        else if constexpr(requires {
            InitSpeech(Deref(p.m_pPedSpeech), &p);
        })return InitSpeech(Deref(p.m_pPedSpeech), &p);
        else return InitSpeech(p, &p);
    }
    inline bool RefreshPlayerVoice(CPlayerPed * p, int) {
        const bool ok = InitPedSpeech( *p);
        if (gMuted)SetPedSpeech( *p, false);
        return ok;
    }
    inline bool ParseFlags5(const Args & a, bool out[5]) {
        for (int i = 0; i < 5; ++i) {
            int v;
            if (!ParseInt(a[i + 1], v))return false;
            out[i] = v != 0;
        }
        return true;
    }
    inline void ReportGfx(bool ok, const std::string & okMsg) {
        if (ok)Ok(okMsg);
        else Err("error: display rejected the colour ramp (exclusive fullscreen works best)");
    }

    // ---- command registry ----
    using Handler = void( * )(const Args & );
    // Tab completion: 'rest' = text after "<command> ", 'sp' = index of the first space in the full
    // line. Push items into r.items and set r.completable = true; r.regionStart is already set to the
    // start of 'rest' (change it when you complete a later word).
    using SuggestFn = void( * )(const std::string & rest, size_t sp, SuggestResult & r);
    struct CmdInfo {
        std::string_view name;
        Handler fn;
        const char *usage;
        SuggestFn suggest;
        bool alias;
    };
    struct Registrar {
        Registrar(const char *name, Handler fn, const char *usage, SuggestFn suggest, bool alias);
    };
    const std::vector < CmdInfo > & AllCommands();
}
#define SA_CAT2(a, b) a##b
#define SA_CAT(a, b) SA_CAT2(a, b)
#define SA_COMMAND(name, fn, usage, suggest) static const ::cmd::Registrar SA_CAT(sa_reg_, __COUNTER__)(name, fn, usage, suggest, false)
#define SA_ALIAS(name, fn, usage, suggest) static const ::cmd::Registrar SA_CAT(sa_reg_, __COUNTER__)(name, fn, usage, suggest, true)
