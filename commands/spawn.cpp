#include "cmd.h"
using namespace cmd;
namespace {
    constexpr int kSpawnSlot = 8;
    template < class M > bool ModelNameIs(const M * mi, unsigned key) {
        if constexpr(requires {
            mi->m_nKey;
        })return (unsigned)mi->m_nKey == key;
        else return true;
    }
    int ParseWeaponArg(std::string_view s) {
        const std::string n = Norm(s);
        if (n == "none" || n == "unarmed" || n == "no")return 0;
        int id = -1;
        if (IsNumber(s)) {
            if (!ParseInt(s, id))id = -1;
        } else {
            id = ResolveWeaponName(s);
            if (id < 0)id = GetWeaponIdByName(s);
        }
        return IsValidWeaponId(id) ? id : -1;
    }
    bool ParseGroupArg(std::string_view s, bool &out) {
        const std::string n = Norm(s);
        if (n == "1" || n == "group" || n == "g" || n == "yes" || n == "y" || n == "true" || n == "follow") {
            out = true;
            return true;
        }
        if (n == "0" || n == "alone" || n == "solo" || n == "no" || n == "n" || n == "false") {
            out = false;
            return true;
        }
        return false;
    }
    void CmdSpawn(const Args & a) {
        if (!a.Has(2)) {
            Usage("spawn <ped <id> | skin <name>> [weapon] [group|alone]");
            return;
        }
        const std::string sub = Norm(a[1]);
        const bool isSkin = sub == "skin";
        int pedId = -1;
        std::string skinName;
        if (sub == "ped") {
            if (!ParseInt(a[2], pedId) || pedId < 0 || pedId >= kMaxModels) {
                Err("error: invalid ped id");
                return;
            }
            CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[pedId];
            if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_PED) {
                Err("error: not a ped model");
                return;
            }
        } else if (isSkin) {
            if (a[2].size() > 7) {
                Err("error: special actor name must be <= 7 chars");
                return;
            }
            skinName = ToLower(a[2]);
        } else {
            Usage("spawn <ped <id> | skin <name>> [weapon] [group|alone]");
            return;
        }
        int weapon = 0;
        if (a.Has(3)) {
            weapon = ParseWeaponArg(a[3]);
            if (weapon < 0) {
                Err("error: unknown weapon (Tab after 'spawn ped <id> ' lists them, 'none' = unarmed)");
                return;
            }
        }
        bool group = false;
        if (a.Has(4) && !ParseGroupArg(a[4], group)) {
            Err("error: 4th arg must be 'group' or 'alone' (1 / 0)");
            return;
        }
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        int model = pedId;
        if (isSkin) {
            model = kSpecialBaseId + kSpawnSlot;
            CStreaming::SetSpecialCharIsDeletable(kSpawnSlot);
            CStreaming::RequestSpecialChar(kSpawnSlot, skinName.c_str(), GAME_REQUIRED);
            CStreaming::LoadAllRequestedModels(false);
            CBaseModelInfo * mi = HasModelInfo(model) ? CModelInfo::ms_modelInfoPtrs[model] : nullptr;
            if (!CStreaming::HasSpecialCharLoaded(kSpawnSlot) || !ModelLoaded(model) || !mi) {
                CStreaming::SetSpecialCharIsDeletable(kSpawnSlot);
                Err("error: special actor '" + skinName + "' not found");
                return;
            }
            if (!ModelNameIs(mi, CKeyGen::GetUppercaseKey(skinName.c_str()))) {
                Err("error: the spawn skin slot is still used by an earlier spawned skin (remove that ped first)");
                return;
            }
        } else {
            CStreaming::RequestModel(model, GAME_REQUIRED);
            CStreaming::LoadAllRequestedModels(false);
            if (!ModelLoaded(model)) {
                Err("error: ped model " + std::to_string(model) + " failed to load");
                return;
            }
        }
        if (weapon) {
            int w[3] = {
                -1, -1, -1
            };
            RequestWeaponModels((eWeaponType)weapon, w);
            CStreaming::LoadAllRequestedModels(false);
        }
        const int me = CPools::GetPedRef(p);
        float x = 0.0f, y = 0.0f, z = 0.0f;
        Command<Commands::GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS>(me, 0.0f, 2.0f, 0.0f, &x, &y, &z);
        float gz = z - 1.0f;
        float probe = 0.0f;
        Command<Commands::GET_GROUND_Z_FOR_3D_COORD>(x, y, z + 1.0f, &probe);
        if (std::fabs(probe - gz) < 3.0f)gz = probe;
        int handle = -1;
        Command<Commands::CREATE_CHAR>(4, model, x, y, gz, &handle);
        if (handle < 0) {
            Err("error: could not create the ped");
            return;
        }
        if (weapon) {
            Command<Commands::GIVE_WEAPON_TO_CHAR>(handle, weapon, 500);
            Command<Commands::SET_CURRENT_CHAR_WEAPON>(handle, weapon);
        }
        if (group) {
            int g = -1;
            Command<Commands::GET_PLAYER_GROUP>(CWorld::PlayerInFocus, &g);
            Command<Commands::SET_GROUP_MEMBER>(g, handle);
        }
        Command<Commands::MARK_CHAR_AS_NO_LONGER_NEEDED>(handle);
        if (isSkin)CStreaming::SetSpecialCharIsDeletable(kSpawnSlot);
        else CStreaming::SetModelIsDeletable(model);
        std::string msg = isSkin ? "spawned skin " + skinName : "spawned ped " + std::to_string(pedId);
        if (weapon)msg += ", weapon " + std::to_string(weapon);
        msg += group ? ", in your group" : ", alone";
        Ok(msg);
    }
    void SuggestSpawn(const std::string & rest, size_t sp, SuggestResult & r) {
        size_t tokenStart = 0, done = 0;
        for (size_t i = 0; i < rest.size(); ++i)if (rest[i] == ' ') {
            ++done;
            tokenStart = i + 1;
        }
        const std::string cur = Norm(rest.substr(tokenStart));
        r.regionStart = sp + 1 + tokenStart;
        if (done == 0) {
            for (const char *s : {
                "ped", "skin"
            })if (std::string_view(s).starts_with(cur))r.items.push_back( {
                s, std::string_view(s) == "ped" ? "<model id>" : "<special actor name>"
            });
        } else if (done == 2) {
            if (std::string_view("none").starts_with(cur))r.items.push_back( {
                "none", "unarmed"
            });
            for (const auto &w : WeaponTable())if (std::string_view(w.name).starts_with(cur))r.items.push_back( {
                w.name, "id " + std::to_string(w.id)
            });
        } else if (done == 3) {
            if (std::string_view("group").starts_with(cur))r.items.push_back( {
                "group", "joins your group (follows you)"
            });
            if (std::string_view("alone").starts_with(cur))r.items.push_back( {
                "alone", "stands there"
            });
        }
        r.completable = true;
    }
}

SA_COMMAND("spawn", CmdSpawn, "<ped <id> | skin <name>> [weapon] [group|alone]", SuggestSpawn);
