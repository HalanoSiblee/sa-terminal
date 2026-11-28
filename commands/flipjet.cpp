#include "cmd.h"
#include "common.h"
using namespace cmd;
namespace {
    void CmdFlip(const Args & ) {
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        CVehicle * v = FindPlayerVehicle( -1, false);
        if (!v) {
            Err("error: not in a vehicle");
            return;
        }
        const float heading = v->GetHeading();
        const CVector pos = v->GetPosition();
        v->SetPosn(CVector(pos.x, pos.y, pos.z + 1.0f));
        v->SetOrientation(0.0f, 0.0f, heading);
        v->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        v->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        Ok("vehicle flipped");
    }
    void CmdJetpack(const Args & ) {
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        if (p->bInVehicle) {
            Err("error: cannot equip jetpack while in a vehicle");
            return;
        }
        CCheat::JetpackCheat();
        Ok("jetpack toggled");
    }
}

SA_COMMAND("flip", CmdFlip, "   (flip current vehicle)", nullptr);
SA_COMMAND("jetpack", CmdJetpack, "   (toggle jetpack)", nullptr);
