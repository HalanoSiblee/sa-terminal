#include "cmd.h"
using namespace cmd;
namespace {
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
}

SA_COMMAND("vim", CmdVim, "<b> <f> <e> <c> <m>   (1 or 0)", nullptr);
