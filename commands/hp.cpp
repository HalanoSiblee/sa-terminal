#include "cmd.h"
using namespace cmd;
namespace {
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
}

SA_COMMAND("hp", CmdHp, "<value>", nullptr);
