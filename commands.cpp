#include "terminal.h"
#include "CPools.h"
#include "extensions/ScriptCommands.h"
#include <string_view>
#include <vector>
#include <algorithm>
#include <type_traits>
#include <psapi.h>
#include <cpuid.h>
namespace {
    constexpr int kMaxModels = 20000;
    constexpr int kFirstVehicle = 400, kLastVehicle = 611;
    constexpr int kMaxWeaponId = 46;
    constexpr int kWeatherCount = 23;
    constexpr int kMaxCarColour = 126;
    constexpr float kWorldLimit = 3000.0f;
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
    Args Tokenize(std::string_view s) {
        Args a;
        size_t i = 0;
        while (i < s.size() && a.n < 6) {
            while (i < s.size() && s[i] == ' ')++i;
            const size_t start = i;
            while (i < s.size() && s[i] != ' ')++i;
            if (i > start)a.v[a.n++] = s.substr(start, i - start);
        }
        return a;
    }
    void Err(const std::string & m) {
        AddToHistory(m, kColRed);
    }
    void Ok(const std::string & m) {
        AddToHistory(m, kColWhite);
    }
    void Usage(const char *u) {
        AddToHistory(std::string("usage: ") + u, kColRed);
    }
    bool GameBusy() {
        return FrontEndMenuManager.m_bMenuActive || CTimer::m_UserPause || CTimer::m_CodePause || CCutsceneMgr::ms_running;
    }
    enum : unsigned {
        kAllowVehicle = 1, kAllowDead = 2
    };
    CPlayerPed * RequirePlayer(unsigned flags = 0) {
        if (GameBusy()) {
            Err("error: not available while paused/menu/cutscene");
            return nullptr;
        }
        CPlayerPed * p = FindPlayerPed(0);
        if (!p) {
            Err("error: player not found");
            return nullptr;
        }
        if (!(flags & kAllowDead) && p->m_fHealth <= 0.0f) {
            Err("error: player is dead");
            return nullptr;
        }
        if (!(flags & kAllowVehicle) && FindPlayerVehicle( -1, false)) {
            Err("error: exit the vehicle first");
            return nullptr;
        }
        return p;
    }
    CVehicle * RequireVehicle() {
        CVehicle * v = GetPlayerVehicle();
        if (!v)Err("error: not in a vehicle");
        return v;
    }
    bool HasModelInfo(int id) {
        return id > 0 && id < kMaxModels && CModelInfo::ms_modelInfoPtrs[id] != nullptr;
    }
    bool ModelLoaded(int id) {
        return id >= 0 && id < kMaxModels && CModelInfo::ms_modelInfoPtrs[id] && CStreaming::ms_aInfoForModel[id].m_nLoadState == LOADSTATE_LOADED;
    }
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
    Job gJob;
    void ArmJob(Job && j, unsigned timeoutMs) {
        j.deadline = GetTickCount64() + timeoutMs;
        gJob = std::move(j);
        gJobActive = true;
    }
    void AnnounceLoading() {
        if (gJobActive && !gJob.label.empty())AddToHistory("loading " + gJob.label + "...", kColGrey);
    }
    bool AllLoaded(const int *ids, int n) {
        for (int i = 0; i < n; ++i)if (!ModelLoaded(ids[i]))return false;
        return true;
    }
    int RequestWeaponModels(eWeaponType type, int out[3]) {
        CWeaponInfo * wi = CWeaponInfo::GetWeaponInfo(type);
        if (!wi)return 0;
        int n = 0;
        auto add = [ & ](int id) {
            if (HasModelInfo(id) && std::find(out, out + n, id) == out + n)out[n++] = id;
        };
        add(wi->m_nModelId);
        add(wi->m_nModelId2);
        if (type == WEAPONTYPE_MINIGUN) {
            int idx = -1;
            if (CModelInfo::GetModelInfo("minigun2", &idx))add(idx);
        }
        for (int i = 0; i < n; ++i)CStreaming::RequestModel(out[i], GAME_REQUIRED);
        return n;
    }
    template < class T > int GetActiveWeaponSlot(const T & p) {
        if constexpr(requires {
            p.m_nActiveWeaponSlot;
        })return (int)p.m_nActiveWeaponSlot;
        else if constexpr(requires {
            p.m_nCurrentWeapon;
        })return (int)p.m_nCurrentWeapon;
        else return -1;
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
    constexpr int kSpecialBaseId = 290;
    constexpr int kSpecialSlot = 9;
    void SwapPlayerModel(CPlayerPed * p, int newId) {
        const int oldId = (int)p->m_nModelIndex;
        if (oldId == newId)return;
        eWeaponType cur = WEAPONTYPE_UNARMED;
        const int slot = GetActiveWeaponSlot( *p);
        if (slot >= 0 && slot < 13)cur = p->m_aWeapons[slot].m_eWeaponType;
        p->RemoveWeaponModel( -1);
        p->SetModelIndex(newId);
        if (oldId == kSpecialBaseId + kSpecialSlot && newId != oldId) {
            CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
        }
        if (newId == 0) {
            CClothes::RebuildPlayer(p, false);
        } else {
            ReapplyMoveAnims( *p);
        }
        if (cur != WEAPONTYPE_UNARMED) {
            Job j;
            j.kind = JobKind::Weapon;
            j.weapon = cur;
            j.ammo = 0;
            j.nWait = RequestWeaponModels(cur, j.wait);
            if (AllLoaded(j.wait, j.nWait))p->SetCurrentWeapon(cur);
            else ArmJob(std::move(j), 3000);
        }
    }
    std::string Norm(std::string_view s) {
        std::string r;
        r.reserve(s.size());
        for (char c : s) {
            if (c == ' ' || c == '_' || c == '-')continue;
            r.push_back((char)std::tolower((unsigned char)c));
        }
        return r;
    }
    struct WeaponDef {
        const char *name;
        int id;
    };
    constexpr WeaponDef kWeapons[] = {
        {
            "unarmed", 0
        }, {
            "brassknuckle", 1
        }, {
            "golfclub", 2
        }, {
            "nightstick", 3
        }, {
            "knife", 4
        }, {
            "baseballbat", 5
        }, {
            "shovel", 6
        }, {
            "poolcue", 7
        }, {
            "katana", 8
        }, {
            "chainsaw", 9
        }, {
            "dildo", 10
        }, {
            "dildo2", 11
        }, {
            "vibrator", 12
        }, {
            "vibrator2", 13
        }, {
            "flowers", 14
        }, {
            "cane", 15
        }, {
            "grenade", 16
        }, {
            "teargas", 17
        }, {
            "molotov", 18
        }, {
            "pistol", 22
        }, {
            "silenced", 23
        }, {
            "deagle", 24
        }, {
            "shotgun", 25
        }, {
            "sawnoff", 26
        }, {
            "spas12", 27
        }, {
            "uzi", 28
        }, {
            "mp5", 29
        }, {
            "ak47", 30
        }, {
            "m4", 31
        }, {
            "tec9", 32
        }, {
            "rifle", 33
        }, {
            "sniper", 34
        }, {
            "rpg", 35
        }, {
            "heatseeker", 36
        }, {
            "flamethrower", 37
        }, {
            "minigun", 38
        }, {
            "satchel", 39
        }, {
            "detonator", 40
        }, {
            "spraycan", 41
        }, {
            "extinguisher", 42
        }, {
            "camera", 43
        }, {
            "nvg", 44
        }, {
            "infrared", 45
        }, {
            "parachute", 46
        },
    };
    constexpr WeaponDef kWeaponAliases[] = {
        {
            "fist", 0
        }, {
            "brassknuckles", 1
        }, {
            "nitestick", 3
        }, {
            "bat", 5
        }, {
            "dildo1", 10
        }, {
            "vibe1", 12
        }, {
            "vibe2", 13
        }, {
            "colt45", 22
        }, {
            "silencedpistol", 23
        }, {
            "deserteagle", 24
        }, {
            "chromegun", 25
        }, {
            "sawnoffshotgun", 26
        }, {
            "combatshotgun", 27
        }, {
            "spas", 27
        }, {
            "microuzi", 28
        }, {
            "countryrifle", 33
        }, {
            "sniperrifle", 34
        }, {
            "rocketlauncher", 35
        }, {
            "heatseek", 36
        }, {
            "flame", 37
        }, {
            "nightvision", 44
        }, {
            "thermal", 45
        },
    };
    int ResolveWeaponName(std::string_view raw) {
        const std::string n = Norm(raw);
        if (n.empty())return -1;
        for (const auto &w : kWeapons)if (n == w.name)return w.id;
        for (const auto &w : kWeaponAliases)if (n == w.name)return w.id;
        return -1;
    }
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
    #include "items.hpp"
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
    bool gMuted = false;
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
    bool RefreshPlayerVoice(CPlayerPed * p, int) {
        const bool ok = InitPedSpeech( *p);
        if (gMuted)SetPedSpeech( *p, false);
        return ok;
    }
    void CmdChangeMe(const Args & a) {
        int id;
        if (!ParseInt(a[1], id)) {
            Usage("changeme <ped_id>");
            return;
        }
        if (id < 0 || id >= kMaxModels) {
            Err("error: id out of bounds");
            return;
        }
        CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[id];
        if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_PED) {
            Err("error: not a ped model");
            return;
        }
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        if (id == 0) {
            SwapPlayerModel(p, 0);
            const bool voiced0 = RefreshPlayerVoice(p, 0);
            Ok(std::string("model -> 0") + (voiced0 ? " (voice updated)" : ""));
            return;
        }
        CStreaming::RequestModel(id, GAME_REQUIRED);
        Job j;
        j.kind = JobKind::Ped;
        j.model = id;
        j.label = "model " + std::to_string(id);
        ArmJob(std::move(j), 5000);
        ProcessJobs();
        AnnounceLoading();
    }
    void CmdSkin(const Args & a) {
        if (!a.Has(1)) {
            Usage("skin <special_name>");
            return;
        }
        if (a[1].size() > 7) {
            Err("error: special actor name must be <= 7 chars (e.g. tenpen, sweet, ryder)");
            return;
        }
        const std::string name = ToLower(a[1]);
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        const int modelId = kSpecialBaseId + kSpecialSlot;
        if (p->m_nModelIndex == modelId) {
            SwapPlayerModel(p, 0);
        }
        CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
        CStreaming::RequestSpecialChar(kSpecialSlot, name.c_str(), GAME_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
        if (!CStreaming::HasSpecialCharLoaded(kSpecialSlot) || !ModelLoaded(modelId)) {
            CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
            Err("error: special actor '" + name + "' not found");
            return;
        }
        SwapPlayerModel(p, modelId);
        AddToHistory("skin applied -> " + name, kColGreen);
    }
    bool IsValidWeaponId(int id) {
        return id >= 0 && id <= kMaxWeaponId && !(id >= 19 && id <= 21);
    }
    void CmdWeapon(const Args & a) {
        if (!a.Has(1)) {
            Usage("weapon <id|name> [ammo]");
            return;
        }
        int id = -1;
        if (IsNumber(a[1])) {
            if (!ParseInt(a[1], id))id = -1;
        } else {
            std::string nameStr(a[1]);
            for (size_t i = 2; i < a.n; ++i) {
                if (IsNumber(a[i]))break;
                nameStr += ' ';
                nameStr += a[i];
            }
            id = ResolveWeaponName(nameStr);
            if (id < 0)id = GetWeaponIdByName(nameStr);
        }
        if (!IsValidWeaponId(id)) {
            Err("error: unknown weapon (press Tab after 'weapon ' to list)");
            return;
        }
        int ammo = 500;
        for (size_t i = 2; i < a.n; ++i) {
            if (IsNumber(a[i])) {
                if (!ParseInt(a[i], ammo))ammo = 500;
                break;
            }
        }
        ammo = std::clamp(ammo, 1, 99999);
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        Job j;
        j.kind = JobKind::Weapon;
        j.weapon = (eWeaponType)id;
        j.ammo = ammo;
        j.nWait = RequestWeaponModels(j.weapon, j.wait);
        CStreaming::LoadAllRequestedModels(false);
        j.label = "weapon " + std::to_string(id);
        ArmJob(std::move(j), 5000);
        ProcessJobs();
        AnnounceLoading();
    }
    void CmdFightStyle(const Args & a) {
        int style;
        if (!ParseInt(a[1], style) || style < 4 || style > 16) {
            Usage("fightstyle <4-16>");
            Err("valid styles: 4-16");
            return;
        }
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        p->m_nFightingStyle = (unsigned char)style;
        Ok("fight style -> " + std::to_string(style));
    }
    bool IsTrainModel(int id) {
        return id == 537 || id == 538 || id == 569 || id == 570 || id == 590;
    }
    void CmdVeh(const Args & a) {
        if (!a.Has(1)) {
            Usage("veh <id|name>");
            return;
        }
        int id = -1;
        if (IsNumber(a[1])) {
            if (!ParseInt(a[1], id))id = -1;
        } else id = GetVehicleIdByName(a[1]);
        if (id < kFirstVehicle || id > kLastVehicle) {
            Err("error: invalid vehicle id");
            return;
        }
        if (IsTrainModel(id)) {
            Err("error: trains can't be spawned");
            return;
        }
        if (!RequirePlayer(kAllowVehicle))return;
        CStreaming::RequestModel(id, GAME_REQUIRED);
        Job j;
        j.kind = JobKind::Vehicle;
        j.model = id;
        j.label = "vehicle " + std::to_string(id);
        ArmJob(std::move(j), 8000);
        ProcessJobs();
        AnnounceLoading();
    }
    template < class V > void LoadSceneAt(V pos) {
        if constexpr(requires {
            CStreaming::LoadScene(pos);
        })CStreaming::LoadScene(pos);
        else if constexpr(requires {
            CStreaming::LoadScene( &pos);
        })CStreaming::LoadScene( &pos);
        if constexpr(requires {
            CStreaming::LoadSceneCollision(pos);
        })CStreaming::LoadSceneCollision(pos);
        else if constexpr(requires {
            CStreaming::LoadSceneCollision( &pos);
        })CStreaming::LoadSceneCollision( &pos);
        CStreaming::LoadAllRequestedModels(false);
    }
    template < class E > void ForceOutside(E & e) {
        if constexpr(requires {
            e.m_nAreaCode = 0;
        })e.m_nAreaCode = 0;
    }
    template < class G = CGame > void ResetCurrentArea() {
        if constexpr(requires {
            G::currArea = 0;
        })G::currArea = 0;
    }
    void CmdTp(const Args & a) {
        float x, y, z = 0.0f;
        if (!ParseFloat(a[1], x) || !ParseFloat(a[2], y)) {
            Usage("tp <x> <y> [z]");
            return;
        }
        if (std::fabs(x) > kWorldLimit || std::fabs(y) > kWorldLimit) {
            Err("error: coords outside the map");
            return;
        }
        if (a.Has(3) && (!ParseFloat(a[3], z) || z < -100.0f || z > 1000.0f)) {
            Err("error: invalid z");
            return;
        }
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        CVehicle * v = GetPlayerVehicle();
        LoadSceneAt(CVector(x, y, a.Has(3) ? z : 50.0f));
        if (!a.Has(3)) {
            z = CWorld::FindGroundZForCoord(x, y);
            if (z < 1.0f) {
                Err("error: no ground at those coordinates (try adding a z value)");
                return;
            }
            z += 1.0f;
        }
        if (std::fabs(x) < kWorldLimit - 50.0f && std::fabs(y) < kWorldLimit - 50.0f) {
            CWorld::ClearExcitingStuffFromArea(CVector(x, y, z), 10.0f, false);
        }
        if (v) {
            v->Teleport(CVector(x, y, z), false);
            v->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            ForceOutside( *v);
        } else {
            p->Teleport(CVector(x, y, z), false);
            p->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        }
        ForceOutside( *p);
        ResetCurrentArea();
        char buf[64];
        std::snprintf(buf, sizeof(buf), "teleported -> %.1f, %.1f, %.1f", x, y, z);
        Ok(buf);
    }
    void CmdLock(const Args & ) {
        if (CVehicle * v = RequireVehicle()) {
            v->bIsLocked = !v->bIsLocked;
            Ok(std::string("vehicle locked: ") + (v->bIsLocked ? "ON" : "OFF"));
        }
    }
    void CmdEngine(const Args & ) {
        if (CVehicle * v = RequireVehicle()) {
            v->bEngineOn = !v->bEngineOn;
            Ok(std::string("engine: ") + (v->bEngineOn ? "ON" : "OFF"));
        }
    }
    void CmdLight(const Args & ) {
        if (CVehicle * v = RequireVehicle()) {
            v->bLightsOn = !v->bLightsOn;
            Ok(std::string("lights: ") + (v->bLightsOn ? "ON" : "OFF"));
        }
    }
    void CmdVcol(const Args & a) {
        int c[4] = {
            0, 0, 0, 0
        };
        int n = 0;
        for (size_t i = 1; i <= 4 && a.Has(i); ++i) {
            if (!ParseInt(a[i], c[n])) {
                Err("error: colour '" + std::string(a[i]) + "' is not a number");
                return;
            }
            ++n;
        }
        if (n < 2) {
            Usage("vcol <primary> <secondary> [tertiary] [quaternary]   (0-126)");
            return;
        }
        for (int i = 0; i < n; ++i)if (c[i] < 0 || c[i] > kMaxCarColour) {
            Err("error: colour ids must be 0-126");
            return;
        }
        CVehicle * v = RequireVehicle();
        if (!v)return;
        v->m_nPrimaryColor = (unsigned char)c[0];
        v->m_nSecondaryColor = (unsigned char)c[1];
        std::string msg = "colors -> " + std::to_string(c[0]) + ", " + std::to_string(c[1]);
        if (n >= 3) {
            v->m_nTertiaryColor = (unsigned char)c[2];
            msg += ", " + std::to_string(c[2]);
        }
        if (n >= 4) {
            v->m_nQuaternaryColor = (unsigned char)c[3];
            msg += ", " + std::to_string(c[3]);
        }
        Ok(msg);
    }
    void CmdGameSpeed(const Args & a) {
        float s;
        if (!ParseFloat(a[1], s)) {
            Usage("gamespeed <0.0 - 1.0>");
            return;
        }
        s = std::clamp(s, 0.0f, 1.0f);
        CTimer::ms_fTimeScale = s;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "game speed -> %.2f", s);
        Ok(buf);
    }
    void CmdTime(const Args & a) {
        int h;
        if (!ParseInt(a[1], h)) {
            Usage("time <0-23>");
            return;
        }
        h = std::clamp(h, 0, 23);
        CClock::SetGameClock((unsigned char)h, 0, CClock::ms_nGameClockDays);
        Ok("time -> " + std::to_string(h) + ":00");
    }
    void CmdWeather(const Args & a) {
        int id;
        if (!ParseInt(a[1], id)) {
            Usage("weather <0-22>");
            return;
        }
        if (id < 0 || id >= kWeatherCount) {
            Err("error: weather id must be 0-22");
            return;
        }
        CWeather::ForceWeatherNow((short)id);
        Ok("weather -> " + std::to_string(id));
    }
    constexpr int kDoorNode[6] = {
        9, 18, 16, 12, 17, 13
    };
    bool DoorAvailable(CVehicle * v, int door) {
        return v->IsComponentPresent(kDoorNode[door]) && !v->IsDoorMissing((eDoors)door);
    }
    void CmdDoor(const Args & a) {
        int d;
        if (!ParseInt(a[1], d) || d < -1 || d > 5) {
            Usage("door <0-5 or -1 for all>");
            return;
        }
        CVehicle * v = RequireVehicle();
        if (!v)return;
        CPlayerPed * p = FindPlayerPed(0);
        if (d == -1) {
            static bool allOpen = false;
            allOpen = !allOpen;
            for (int i = 0; i <= 5; ++i) {
                if (DoorAvailable(v, i)) {
                    v->OpenDoor(p, kDoorNode[i], (eDoors)i, allOpen ? 1.0f : 0.0f, true);
                }
            }
            Ok(allOpen ? "opened all doors" : "closed all doors");
        } else {
            if (!DoorAvailable(v, d)) {
                Err("error: this vehicle has no such door");
                return;
            }
            bool isClosed = v->IsDoorClosed((eDoors)d);
            v->OpenDoor(p, kDoorNode[d], (eDoors)d, isClosed ? 1.0f : 0.0f, true);
            Ok(isClosed ? "opened door " + std::to_string(d) : "closed door " + std::to_string(d));
        }
    }
    void CmdHp(const Args & a) {
        int val;
        if (!ParseInt(a[1], val)) {
            Usage("hp <value>");
            return;
        }
        if (CPlayerPed * p = RequirePlayer(kAllowVehicle | kAllowDead)) {
            p->m_fHealth = (float)std::max(val, 0);
            Ok("hp -> " + std::to_string(std::max(val, 0)));
        }
    }
    void CmdArmor(const Args & a) {
        int val;
        if (!ParseInt(a[1], val)) {
            Usage("armor <value>");
            return;
        }
        if (CPlayerPed * p = RequirePlayer(kAllowVehicle | kAllowDead)) {
            p->m_fArmour = (float)std::max(val, 0);
            Ok("armor -> " + std::to_string(std::max(val, 0)));
        }
    }
    void CmdMoney(const Args & a) {
        std::string_view s = a[1];
        if (s.empty()) {
            Usage("money <amount | +amount | -amount>");
            return;
        }
        int mode = 0;
        if (s[0] == '+') {
            mode = 1;
            s.remove_prefix(1);
        } else if (s[0] == '-') {
            mode = -1;
            s.remove_prefix(1);
        }
        int amount;
        if (!ParseInt(s, amount) || amount < 0) {
            Err("error: invalid amount");
            return;
        }
        CPlayerInfo & info = CWorld::Players[CWorld::PlayerInFocus];
        int64_t v = (mode == 1) ? (int64_t)info.m_nMoney + amount : (mode == -1) ? (int64_t)info.m_nMoney - amount : amount;
        v = std::clamp<int64_t>(v, 0, INT32_MAX);
        info.m_nMoney = (int)v;
        Ok("money -> " + std::to_string((int)v));
    }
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
    bool ParseFlags5(const Args & a, bool out[5]) {
        for (int i = 0; i < 5; ++i) {
            int v;
            if (!ParseInt(a[i + 1], v))return false;
            out[i] = v != 0;
        }
        return true;
    }
    void CmdPim(const Args & a) {
        bool f[5];
        if (!ParseFlags5(a, f)) {
            Usage("pim <b> <f> <e> <c> <m> (1 or 0)");
            return;
        }
        if (CPlayerPed * p = RequirePlayer(kAllowVehicle)) {
            p->bBulletProof = f[0];
            p->bFireProof = f[1];
            p->bExplosionProof = f[2];
            p->bCollisionProof = f[3];
            p->bMeleeProof = f[4];
            Ok("player proofs set");
        }
    }
    void CmdVim(const Args & a) {
        bool f[5];
        if (!ParseFlags5(a, f)) {
            Usage("vim <b> <f> <e> <c> <m> (1 or 0)");
            return;
        }
        if (CVehicle * v = RequireVehicle()) {
            v->bBulletProof = f[0];
            v->bFireProof = f[1];
            v->bExplosionProof = f[2];
            v->bCollisionProof = f[3];
            v->bMeleeProof = f[4];
            Ok("vehicle proofs set");
        }
    }
    void CmdDb(const Args & a) {
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        CPlayerInfo & info = CWorld::Players[CWorld::PlayerInFocus];
        CCheat::DrivebyCheat();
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
    void CmdXyz(const Args & ) {
        CPlayerPed * p = RequirePlayer(kAllowVehicle | kAllowDead);
        if (!p)return;
        CVehicle * veh = GetPlayerVehicle();
        CVector pos = veh ? veh->GetPosition() : p->GetPosition();
        float rad = p->m_fHeadingCurrent;
        if (veh && veh->m_matrix)rad = std::atan2( -veh->m_matrix->up.x, veh->m_matrix->up.y);
        float deg = rad * 57.29577951f;
        deg = std::fmod(deg, 360.0f);
        if (deg < 0.0f)deg += 360.0f;
        char line[160];
        std::snprintf(line, sizeof(line), "x=%.3f  y=%.3f  z=%.3f  angle=%.1f", (double)pos.x, (double)pos.y, (double)pos.z, (double)deg);
        Ok(line);
        if (FILE *f = std::fopen("saterm.log", "a")) {
            const std::time_t now = std::time(nullptr);
            char stamp[32] = "";
            if (const std::tm * tm = std::localtime( &now))std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", tm);
            std::fprintf(f, "[%s] %s%s\n", stamp, line, veh ? "  (in vehicle)" : "");
            std::fclose(f);
        } else {
            Err("warning: could not write saterm.log");
        }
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
    template < class W > int GetWeaponAmmo(const W & w) {
        if constexpr(requires {
            w.m_nTotalAmmo;
        })return (int)w.m_nTotalAmmo;
        else if constexpr(requires {
            w.m_nAmmoTotal;
        })return (int)w.m_nAmmoTotal;
        else return 1;
    }
    void CmdDrop(const Args & ) {
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        const int slot = GetActiveWeaponSlot( *p);
        if (slot < 0 || slot >= 13) {
            Err("error: no weapon selected");
            return;
        }
        const int type = (int)p->m_aWeapons[slot].m_eWeaponType;
        if (type == (int)WEAPONTYPE_UNARMED) {
            Err("error: nothing in hand to drop");
            return;
        }
        const int ammo = std::max(GetWeaponAmmo(p->m_aWeapons[slot]), 1);
        CWeaponInfo * wi = CWeaponInfo::GetWeaponInfo((eWeaponType)type);
        if (!wi || !HasModelInfo(wi->m_nModelId)) {
            Err("error: this weapon can't be dropped");
            return;
        }
        const int model = wi->m_nModelId;
        const float h = p->m_fHeadingCurrent;
        const CVector pos = p->GetPosition();
        const float x = pos.x - std::sin(h) * 1.6f, y = pos.y + std::cos(h) * 1.6f, z = pos.z - 0.6f;
        Command<Commands::REMOVE_WEAPON_FROM_CHAR>(CPools::GetPedRef(p), type);
        int handle = -1;
        Command<Commands::CREATE_PICKUP_WITH_AMMO>(model, 3, ammo, x, y, z, &handle);
        std::string nm = std::to_string(type);
        for (const auto &w : kWeapons)if (w.id == type) {
            nm = w.name;
            break;
        }
        Ok("dropped " + nm + " (ammo " + std::to_string(ammo) + ")");
    }
    ULONGLONG FtToU(const FILETIME & f) {
        return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime;
    }
    std::string HMS(ULONGLONG sec) {
        char b[32];
        std::snprintf(b, sizeof(b), "%02u:%02u:%02u", (unsigned)(sec / 3600), (unsigned)((sec / 60) % 60), (unsigned)(sec % 60));
        return b;
    }
    std::string CpuBrand() {
        unsigned int r[12] = {
            0
        };
        unsigned int a, b, c, d;
        if (!__get_cpuid(0x80000000u, &a, &b, &c, &d) || a < 0x80000004u)return "unknown CPU";
        for (unsigned i = 0; i < 3; ++i)__get_cpuid(0x80000002u + i, &r[i * 4], &r[i * 4 + 1], &r[i * 4 + 2], &r[i * 4 + 3]);
        std::string s(reinterpret_cast<const char * >(r), strnlen(reinterpret_cast<const char * >(r), 48));
        std::string out;
        for (char ch : s) {
            if (ch == ' ' && (out.empty() || out.back() == ' '))continue;
            out.push_back(ch);
        }
        while (!out.empty() && out.back() == ' ')out.pop_back();
        return out.empty() ? std::string("unknown CPU") : out;
    }
    template < class P > std::string PoolStr(const char *name, P * pool) {
        if constexpr(requires {
            pool->GetNoOfUsedSpaces();
            pool->GetSize();
        }) {
            if (!pool)return std::string(name) + " n/a";
            char b[64];
            std::snprintf(b, sizeof(b), "%s %d/%d", name, (int)pool->GetNoOfUsedSpaces(), (int)pool->GetSize());
            return b;
        } else return std::string(name) + " n/a";
    }
    template < class S = CStreaming > std::string StreamMemStr() {
        if constexpr(requires {
            S::ms_memoryUsed;
            S::ms_memoryAvailable;
        }) {
            char b[64];
            std::snprintf(b, sizeof(b), "   mem %u / %u MB", (unsigned)(S::ms_memoryUsed >> 20), (unsigned)(S::ms_memoryAvailable >> 20));
            return b;
        } else return "";
    }
    void CmdGtaFetch(const Args & ) {
        gKeepOpen = true;
        SYSTEM_INFO si;
        GetSystemInfo( &si);
        const unsigned threads = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
        MEMORYSTATUSEX ms {
        };
        ms.dwLength = sizeof(ms);
        GlobalMemoryStatusEx( &ms);
        PROCESS_MEMORY_COUNTERS_EX pmc {
        };
        pmc.cb = sizeof(pmc);
        GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS * >( &pmc), sizeof(pmc));
        FILETIME ftCreate, ftExit, ftKernel, ftUser, ftNow;
        GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &ftKernel, &ftUser);
        GetSystemTimeAsFileTime( &ftNow);
        const ULONGLONG proc = FtToU(ftKernel) + FtToU(ftUser), now = FtToU(ftNow), start = FtToU(ftCreate);
        const double avg = now > start ? 100.0 * (double)proc / (double)(now - start) / threads : 0.0;
        static ULONGLONG prevProc = 0, prevNow = 0;
        double since = avg;
        if (prevNow && now > prevNow)since = 100.0 * (double)(proc - prevProc) / (double)(now - prevNow) / threads;
        prevProc = proc;
        prevNow = now;
        const ULONGLONG upSec = now > start ? (now - start) / 10000000ULL : 0;
        int total = 0, veh = 0, ped = 0;
        for (int i = 0; i < kMaxModels; ++i) {
            CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[i];
            if (!mi || CStreaming::ms_aInfoForModel[i].m_nLoadState != LOADSTATE_LOADED)continue;
            ++total;
            const auto t = mi->GetModelType();
            if (t == eModelInfoType::MODEL_INFO_VEHICLE)++veh;
            else if (t == eModelInfoType::MODEL_INFO_PED)++ped;
        }
        int txd = 0, col = 0, ipl = 0, ifp = 0;
        for (int i = 20000; i < 26230; ++i) {
            if (CStreaming::ms_aInfoForModel[i].m_nLoadState != LOADSTATE_LOADED)continue;
            if (i < 25000)++txd;
            else if (i < 25255)++col;
            else if (i < 25511)++ipl;
            else if (i >= 25575 && i < 25755)++ifp;
        }
        const auto ver = plugin::GetGameVersion();
        const char *vs = ver == GAME_10US_COMPACT ? "1.0 US (compact)" : ver == GAME_10US_HOODLUM ? "1.0 US (HOODLUM)" : "unsupported exe";
        char b[200];
        std::snprintf(b, sizeof(b), "gtafetch   GTA:SA %s   %dx%d   in-game %02d:%02d   running %s", vs, (int)RsGlobal.maximumWidth, (int)RsGlobal.maximumHeight, (int)CClock::ms_nGameClockHours, (int)CClock::ms_nGameClockMinutes, HMS(upSec).c_str());
        AddToHistory(b, kColGreen);
        std::snprintf(b, sizeof(b), "CPU: %s (%u threads)   game: %.1f%% avg, %.1f%% since last fetch", CpuBrand().c_str(), threads, avg, since);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "RAM: %llu / %llu MB (%lu%%)   game: %.0f MB working set, %.0f MB private", (unsigned long long)((ms.ullTotalPhys - ms.ullAvailPhys) >> 20), (unsigned long long)(ms.ullTotalPhys >> 20), (unsigned long)ms.dwMemoryLoad, (double)pmc.WorkingSetSize / 1048576.0, (double)pmc.PrivateUsage / 1048576.0);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "Address space: %.2f / %.2f GB used (32-bit process)", (double)(ms.ullTotalVirtual - ms.ullAvailVirtual) / 1073741824.0, (double)ms.ullTotalVirtual / 1073741824.0);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "Models loaded: %d   vehicles %d   peds %d   other %d", total, veh, ped, total - veh - ped);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "Streaming: TXD %d   COL %d   IPL %d   IFP %d%s", txd, col, ipl, ifp, StreamMemStr().c_str());
        AddToHistory(b);
        AddToHistory(PoolStr("peds", CPools::ms_pPedPool) + "   " + PoolStr("vehicles", CPools::ms_pVehiclePool) + "   " + PoolStr("objects", CPools::ms_pObjectPool) + "   " + PoolStr("buildings", CPools::ms_pBuildingPool));
    }
    void ReportGfx(bool ok, const std::string & okMsg) {
        if (ok)Ok(okMsg);
        else Err("error: display rejected the colour ramp (exclusive fullscreen works best)");
    }
    void CmdBrightness(const Args & a) {
        float v;
        if (!ParseFloat(a[1], v)) {
            Usage("brightness <10-200>   (100 = default)");
            return;
        }
        if (v < 10.0f || v > 200.0f) {
            Err("error: brightness must be 10-200");
            return;
        }
        ReportGfx(GfxSetBrightness(v / 100.0f), "brightness -> " + std::to_string((int)v) + "%");
    }
    void CmdGamma(const Args & a) {
        float v;
        if (!ParseFloat(a[1], v)) {
            Usage("gamma <0.4-2.5>   (1.0 = default)");
            return;
        }
        if (v < 0.4f || v > 2.5f) {
            Err("error: gamma must be 0.4-2.5");
            return;
        }
        char buf[48];
        std::snprintf(buf, sizeof(buf), "gamma -> %.2f", v);
        ReportGfx(GfxSetGamma(v), buf);
    }
    void CmdHue(const Args & a) {
        if (a.Has(1) && ToLower(a[1]) == "off") {
            ReportGfx(GfxSetHue(0.0f, 0.0f), "hue tint off");
            return;
        }
        float deg;
        if (!ParseFloat(a[1], deg)) {
            Usage("hue <0-360 | off> [strength 0-100]");
            return;
        }
        if (deg < 0.0f || deg > 360.0f) {
            Err("error: hue must be 0-360");
            return;
        }
        float strength = 40.0f;
        if (a.Has(2) && (!ParseFloat(a[2], strength) || strength < 0.0f || strength > 100.0f)) {
            Err("error: strength must be 0-100");
            return;
        }
        ReportGfx(GfxSetHue(deg, strength / 100.0f), "hue -> " + std::to_string((int)deg) + " deg, strength " + std::to_string((int)strength) + "%");
    }
    void CmdSaturation(const Args & a) {
        float v;
        if (!ParseFloat(a[1], v)) {
            Usage("saturation <0-300>   (100 = default, 0 = black & white)");
            return;
        }
        if (v < 0.0f || v > 300.0f) {
            Err("error: saturation must be 0-300");
            return;
        }
        SetSaturation(v / 100.0f);
        Ok("saturation -> " + std::to_string((int)v) + "%" + (v == 100.0f ? "" : "  (small post-process pass while active)"));
    }
    void CmdGfxReset(const Args & ) {
        GfxReset();
        SetSaturation(1.0f);
        Ok("brightness / gamma / hue / saturation reset");
    }
    void CmdExit(const Args & ) {
        GfxShutdown();
        Ok("Exiting game...");
        RsGlobal.quit = true;
    }
    void CmdClear(const Args & ) {
        gKeepOpen = true;
        gHistory.clear();
    }
    void CmdHelp(const Args & ) {
        gKeepOpen = true;
        AddToHistory("--- COMMANDS (type a command + space for options, Tab completes) ---", kColGreen);
        AddToHistory("changeme / skin / weapon / veh / vmod / tp", kColGreen);
        AddToHistory("weather / door / hp / armor / money", kColGreen);
        AddToHistory("lock / engine / light / vcol", kColGreen);
        AddToHistory("gamespeed / time / star / fightstyle", kColGreen);
        AddToHistory("pim / vim / db / walkstyle (ws)", kColGreen);
        AddToHistory("brightness / gamma / hue / saturation / gfxreset", kColGreen);
        AddToHistory("stat / body / xyz / action / drop", kColGreen);
        AddToHistory("mute / gtafetch / clear / exit", kColGreen);
    }
    using Handler = void( * )(const Args & );
    struct Cmd {
        std::string_view name;
        Handler fn;
        const char *usage;
        bool alias = false;
    };
    constexpr Cmd kCmds[] = {
        {
            "changeme", CmdChangeMe, "<ped_id>"
        }, {
            "skin", CmdSkin, "<special_name>   e.g. tenpen, sweet, ryder"
        }, {
            "weapon", CmdWeapon, "<id|name> [ammo]"
        }, {
            "wep", CmdWeapon, "<id|name> [ammo]", true
        }, {
            "veh", CmdVeh, "<id|name>"
        }, {
            "vmod", CmdVmod, "<nitro|wheels|hydraulics|stereo|add|remove> [arg]"
        }, {
            "tp", CmdTp, "<x> <y> [z]"
        }, {
            "lock", CmdLock, ""
        }, {
            "engine", CmdEngine, ""
        }, {
            "light", CmdLight, ""
        }, {
            "vcol", CmdVcol, "<primary> <secondary> [tertiary] [quaternary]   (0-126)"
        }, {
            "gamespeed", CmdGameSpeed, "<0.0 - 1.0>"
        }, {
            "time", CmdTime, "<0-23>"
        }, {
            "weather", CmdWeather, "<0-22>"
        }, {
            "door", CmdDoor, "<0-5 | -1 = all>"
        }, {
            "hp", CmdHp, "<value>"
        }, {
            "armor", CmdArmor, "<value>"
        }, {
            "money", CmdMoney, "<amount | +amount | -amount>"
        }, {
            "star", CmdStar, "<0-6 | -1 = aezakmi>"
        }, {
            "pim", CmdPim, "<b> <f> <e> <c> <m>   (1 or 0)"
        }, {
            "vim", CmdVim, "<b> <f> <e> <c> <m>   (1 or 0)"
        }, {
            "db", CmdDb, "[n]"
        }, {
            "walkstyle", CmdWalkStyle, "[group]   (no group = cycle)"
        }, {
            "ws", CmdWalkStyle, "[group]   (no group = cycle)", true
        }, {
            "fightstyle", CmdFightStyle, "<4-16>"
        }, {
            "brightness", CmdBrightness, "<10-200>   (100 = default)"
        }, {
            "gamma", CmdGamma, "<0.4-2.5>   (1.0 = default)"
        }, {
            "hue", CmdHue, "<0-360 | off> [strength 0-100]"
        }, {
            "saturation", CmdSaturation, "<0-300>   (100 = default)"
        }, {
            "gfxreset", CmdGfxReset, ""
        }, {
            "stat", CmdStat, "<name|id> [value]   (no value = show it)"
        }, {
            "body", CmdBody, "<type> <index|off>  or  <type> <texture> <model>"
        }, {
            "xyz", CmdXyz, ""
        }, {
            "action", CmdAction, "<name | stop>"
        }, {
            "mute", CmdMute, "   (toggle player voice)"
        }, {
            "drop", CmdDrop, "   (drop current weapon)"
        }, {
            "gtafetch", CmdGtaFetch, "   (system + game info)"
        }, {
            "clear", CmdClear, ""
        }, {
            "help", CmdHelp, ""
        }, {
            "exit", CmdExit, ""
        },
    };
}

namespace {
    struct TabState {
        std::string lastOut;
        std::string base;
        int cycle = -1;
    }
    gTab;
    std::string GetLongestCommonPrefix(const std::vector<std::string> &strs) {
        if (strs.empty())return "";
        std::string prefix = strs[0];
        for (size_t i = 1; i < strs.size(); ++i) {
            while (strs[i].find(prefix) != 0) {
                prefix.pop_back();
                if (prefix.empty())return "";
            }
        }
        return prefix;
    }
    bool RestHasNumber(const std::string & rest) {
        const Args t = Tokenize(rest);
        for (size_t i = 0; i < t.n; ++i)if (IsNumber(t[i]))return true;
        return false;
    }
    void BuildSuggestions(const std::string & src, SuggestResult & r) {
        r = SuggestResult {
        };
        if (src.empty())return;
        const size_t sp = src.find(' ');
        if (sp == std::string::npos) {
            const std::string pre = ToLower(src);
            for (const Cmd & c : kCmds)if (!c.alias && c.name.starts_with(pre))r.items.push_back( {
                std::string(c.name), c.usage
            });
            r.regionStart = 0;
            r.completable = true;
            return;
        }
        const std::string cmdName = ToLower(src.substr(0, sp));
        const Cmd * cmd = nullptr;
        for (const Cmd & c : kCmds)if (c.name == cmdName) {
            cmd = &c;
            break;
        }
        if (!cmd)return;
        const std::string rest = src.substr(sp + 1);
        r.regionStart = sp + 1;
        if (cmd->fn == CmdWeapon) {
            if (!RestHasNumber(rest)) {
                const std::string n = Norm(rest);
                for (const auto &w : kWeapons)if (std::string_view(w.name).starts_with(n))r.items.push_back( {
                    w.name, "id " + std::to_string(w.id)
                });
                r.completable = true;
            }
        } else if (cmd->fn == CmdVeh) {
            const size_t lastSp = rest.rfind(' ');
            if (lastSp == std::string::npos) {
                const std::string pre = ToLower(rest);
                for (int i = kFirstVehicle; i <= kLastVehicle; ++i) {
                    if (IsTrainModel(i))continue;
                    CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[i];
                    if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_VEHICLE)continue;
                    auto *vmi = reinterpret_cast<CVehicleModelInfo * >(mi);
                    const size_t len = strnlen(vmi->m_szGameName, 8);
                    if (!len)continue;
                    const std::string name = ToLower(std::string_view(vmi->m_szGameName, len));
                    if (name.starts_with(pre))r.items.push_back( {
                        name, "id " + std::to_string(i)
                    });
                }
                r.completable = true;
            }
        } else if (cmd->fn == CmdWalkStyle) {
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
        } else if (cmd->fn == CmdDoor) {
            if (rest.find(' ') == std::string::npos) {
                static constexpr const char *kDoors[][2] = {
                    {
                        "-1", "all doors"
                    }, {
                        "0", "bonnet"
                    }, {
                        "1", "boot"
                    }, {
                        "2", "front left"
                    }, {
                        "3", "front right"
                    }, {
                        "4", "rear left"
                    }, {
                        "5", "rear right"
                    },
                };
                for (const auto &d : kDoors)if (std::string_view(d[0]).starts_with(rest))r.items.push_back( {
                    d[0], d[1]
                });
                r.completable = true;
            }
        } else if (cmd->fn == CmdStat) {
            if (rest.find(' ') == std::string::npos) {
                const std::string n = Norm(rest);
                for (const auto &d : kStats)if (std::string_view(d.name).starts_with(n))r.items.push_back( {
                    d.name, "id " + std::to_string(d.id)
                });
                r.completable = true;
            }
        } else if (cmd->fn == CmdBody) {
            const size_t sp2 = rest.find(' ');
            if (sp2 == std::string::npos) {
                const std::string n = Norm(rest);
                for (const auto &d : kBodyTypes)if (std::string_view(d.name).starts_with(n))r.items.push_back( {
                    d.name, "type " + std::to_string(d.id)
                });
                r.completable = true;
            } else {
                const int type = ResolveBodyType(std::string_view(rest).substr(0, sp2));
                const std::string tail = rest.substr(sp2 + 1);
                if (type >= 0 && tail.find(' ') == std::string::npos) {
                    r.regionStart = sp + 1 + sp2 + 1;
                    if (std::string_view("off").starts_with(ToLower(tail)))r.items.push_back( {
                        "off", "take it off / default"
                    });
                    const ClothTable t = GetClothTable(type);
                    for (size_t i = 0; i < t.n; ++i) {
                        const std::string idx = std::to_string(i);
                        if (std::string_view(idx).starts_with(tail))r.items.push_back( {
                            idx, std::string(t.items[i].tex) + " / " + t.items[i].model
                        });
                    }
                    r.completable = true;
                }
            }
        } else if (cmd->fn == CmdAction) {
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
        } else if (cmd->fn == CmdVmod) {
            const size_t sp2 = rest.find(' ');
            if (sp2 == std::string::npos) {
                const std::string pre = Norm(rest);
                for (const auto &d : kVmodSubs)if (std::string_view(d.name).starts_with(pre))r.items.push_back( {
                    d.name, d.desc
                });
                r.completable = true;
            } else if (rest.find(' ', sp2 + 1) == std::string::npos) {
                const std::string sub = Norm(rest.substr(0, sp2));
                const std::string pre = Norm(rest.substr(sp2 + 1));
                r.regionStart = sp + 1 + sp2 + 1;
                if (sub == "wheels" || sub == "wheel") {
                    for (const auto &w : kWheelMods)if (std::string_view(w.name).starts_with(pre))r.items.push_back( {
                        w.name, "id " + std::to_string(w.id)
                    });
                } else if (sub == "nitro") {
                    for (const auto &n : kNitroMods)if (std::string_view(n.name).starts_with(pre))r.items.push_back( {
                        n.name, std::string("x") + n.name
                    });
                    if (std::string_view("off").starts_with(pre))r.items.push_back( {
                        "off", "remove nitro"
                    });
                }
                r.completable = true;
            }
        } else if (cmd->fn == CmdHue) {
            if (rest.find(' ') == std::string::npos && std::string_view("off").starts_with(ToLower(rest)))r.items.push_back( {
                "off", "remove tint"
            });
            r.completable = true;
        } else if (cmd->fn == CmdDb) {
            if (rest.find(' ') == std::string::npos && std::string_view("n").starts_with(rest))r.items.push_back( {
                "n", "next drive-by weapon"
            });
            r.completable = true;
        }
        if (r.items.empty()) {
            r.completable = false;
            if (cmd->usage && *cmd->usage) {
                std::string u = "usage: ";
                u += cmd->name;
                u += ' ';
                u += cmd->usage;
                r.items.push_back( {
                    std::move(u), ""
                });
            }
        }
    }
}

const SuggestResult & GetSuggestions(const std::string & input) {
    static SuggestResult cache;
    static std::string cacheKey = "\x01";
    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string & src = cycling ? gTab.base : input;
    static unsigned rev = 0;
    if (src != cacheKey) {
        BuildSuggestions(src, cache);
        cache.revision = ++rev;
        cacheKey = src;
    }
    cache.selected = cycling ? gTab.cycle : -1;
    return cache;
}

bool CompleteCommand(std::string & input, bool reverse) {
    if (input.empty())return false;
    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string src = cycling ? gTab.base : input;
    SuggestResult r;
    BuildSuggestions(src, r);
    if (!r.completable || r.items.empty())return false;
    const std::string head = src.substr(0, r.regionStart);
    const std::string cur = src.substr(r.regionStart);
    std::string out;
    int cycle = -1;
    bool keepState = true;
    if (r.items.size() == 1) {
        out = head + r.items[0].text + " ";
        keepState = false;
    } else {
        std::vector<std::string> texts;
        texts.reserve(r.items.size());
        for (const auto &it : r.items)texts.push_back(it.text);
        const std::string lcp = GetLongestCommonPrefix(texts);
        if (!cycling && !reverse && lcp.size() > cur.size()) {
            out = head + lcp;
        } else {
            const int n = (int)r.items.size();
            if (reverse)cycle = cycling ? ((gTab.cycle <= 0 ? n : gTab.cycle) - 1) : n - 1;
            else cycle = cycling ? (gTab.cycle + 1) % n : 0;
            out = head + r.items[cycle].text + " ";
        }
    }
    if (out == input)return false;
    if (keepState) {
        gTab.base = src;
        gTab.lastOut = out;
        gTab.cycle = cycle;
    } else {
        gTab.base.clear();
        gTab.lastOut.clear();
        gTab.cycle = -1;
    }
    input = out;
    return true;
}

bool ScrollSuggestions(std::string & input, int delta) {
    if (input.empty())return false;
    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string src = cycling ? gTab.base : input;
    SuggestResult r;
    BuildSuggestions(src, r);
    if (!r.completable || r.items.empty())return false;
    if (r.items.size() == 1)return CompleteCommand(input, false);
    const int n = (int)r.items.size();
    const int cur = cycling ? gTab.cycle : -1;
    const int from = cur >= 0 ? cur : (delta > 0 ? -1 : n);
    const int next = std::clamp(from + delta, 0, n - 1);
    if (next == cur)return false;
    const std::string out = src.substr(0, r.regionStart) + r.items[next].text + " ";
    if (out == input)return false;
    gTab.base = src;
    gTab.lastOut = out;
    gTab.cycle = next;
    input = out;
    return true;
}

bool gKeepOpen = false;
bool gJobActive = false;
void ProcessJobs() {
    if (!gJobActive)return;
    if (GameBusy())return;
    const Job & j = gJob;
    bool ready = false;
    switch (j.kind) {
        case JobKind::Ped:
        case JobKind::Vehicle:
            ready = ModelLoaded(j.model);
            break;
        case JobKind::Skin:
            ready = CStreaming::HasSpecialCharLoaded(kSpecialSlot) && ModelLoaded(j.model);
            break;
        case JobKind::Weapon:
            ready = AllLoaded(j.wait, j.nWait);
            break;
        case JobKind::Action:
            ready = Command<Commands::HAS_ANIMATION_LOADED>(kActions[j.ammo].block);
            break;
        default:
            break;
    }
    std::string warn;
    if (!ready) {
        if (GetTickCount64() <= j.deadline)return;
        const bool primaryOk = j.kind == JobKind::Weapon && j.nWait > 0 && ModelLoaded(j.wait[0]);
        if (!primaryOk) {
            const Job failed = std::move(gJob);
            gJobActive = false;
            if (failed.kind == JobKind::Skin)CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
            Err("error: " + failed.label + " failed to load (timeout)");
            return;
        }
        warn = " (secondary model unavailable)";
    }
    const Job done = std::move(gJob);
    gJobActive = false;
    CPlayerPed * p = FindPlayerPed(0);
    if (!p || p->m_fHealth <= 0.0f)return;
    switch (done.kind) {
        case JobKind::Ped:
            SwapPlayerModel(p, done.model);
            CStreaming::SetModelIsDeletable(done.model);
            Ok("model -> " + std::to_string(done.model) + (RefreshPlayerVoice(p, done.model) ? " (voice updated)" : ""));
            break;
        case JobKind::Skin:
            SwapPlayerModel(p, done.model);
            AddToHistory("applied " + done.label, kColGreen);
            break;
        case JobKind::Weapon:
            if (done.ammo > 0)p->GiveWeapon(done.weapon, done.ammo, true);
            p->SetCurrentWeapon(done.weapon);
            if (done.ammo > 0)Ok("weapon -> " + std::to_string((int)done.weapon) + " (ammo " + std::to_string(done.ammo) + ")" + warn);
            break;
        case JobKind::Vehicle:
            CCheat::VehicleCheat(done.model);
            Ok("spawned " + std::to_string(done.model));
            break;
        case JobKind::Action:
            StartAction(p, kActions[done.ammo]);
            break;
        default:
            break;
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

void ExecuteCommand() {
    if (gInput.empty())return;
    const std::string line = std::move(gInput);
    gInput.clear();
    gTab.lastOut.clear();
    gTab.base.clear();
    gTab.cycle = -1;
    AddToHistory("> " + line, kColGrey);
    if (gCmdHistory.empty() || gCmdHistory.back() != line) {
        gCmdHistory.push_back(line);
        if (gCmdHistory.size() > kMaxCmdHistory)gCmdHistory.erase(gCmdHistory.begin());
    }
    gHistoryIndex = -1;
    const Args a = Tokenize(line);
    if (a.n == 0)return;
    const std::string cmd = ToLower(a[0]);
    try {
        for (const Cmd & c : kCmds) {
            if (c.name == cmd) {
                c.fn(a);
                return;
            }
        }
        AddToHistory("unknown command: " + cmd, kColRed);
    } catch ( ... ) {
        AddToHistory("error: command failed", kColRed);
    }
}
