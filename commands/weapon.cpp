#include "cmd.h"
using namespace cmd;
namespace {
    bool RestHasNumber(const std::string & rest) {
        const Args t = Tokenize(rest);
        for (size_t i = 0; i < t.n; ++i)if (IsNumber(t[i]))return true;
        return false;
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
    void SuggestWeapon(const std::string & rest, size_t sp, SuggestResult & r) {
        if (!RestHasNumber(rest)) {
            const std::string n = Norm(rest);
            for (const auto &w : WeaponTable())if (std::string_view(w.name).starts_with(n))r.items.push_back( {
                w.name, "id " + std::to_string(w.id)
            });
            r.completable = true;
        }
        (void)sp;
    }
}

SA_COMMAND("weapon", CmdWeapon, "<id|name> [ammo]", SuggestWeapon);
SA_ALIAS("wep", CmdWeapon, "<id|name> [ammo]", SuggestWeapon);
