#include "cmd.h"
using namespace cmd;
namespace {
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
}

SA_COMMAND("pim", CmdPim, "<b> <f> <e> <c> <m>   (1 or 0)", nullptr);
