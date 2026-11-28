#include "cmd.h"
using namespace cmd;
namespace {
    void CmdDrop(const Args & ) {
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        const int ped = CPools::GetPedRef(p);
        int type = 0;
        Command<Commands::GET_CURRENT_CHAR_WEAPON>(ped, &type);
        if (type == (int)WEAPONTYPE_UNARMED) {
            Err("error: nothing in hand to drop");
            return;
        }
        int slot = -1;
        for (int i = 0; i < 13; ++i) {
            if ((int)p->m_aWeapons[i].m_eWeaponType == type) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            Err("error: held weapon " + std::to_string(type) + " not found in the ped's weapon slots");
            return;
        }
        int ammo = 0;
        Command<Commands::GET_AMMO_IN_CHAR_WEAPON>(ped, type, &ammo);
        std::string nm = std::to_string(type);
        for (const auto &w : WeaponTable()) {
            if (w.id == type) {
                nm = w.name;
                break;
            }
        }
        Command<Commands::REMOVE_WEAPON_FROM_CHAR>(ped, type);
        Ok("dropped " + nm + " (type " + std::to_string(type) + ", slot " + std::to_string(slot) + ", ammo " + std::to_string(ammo) + ")");
    }
}

SA_COMMAND("drop", CmdDrop, "   (remove current weapon)", nullptr);