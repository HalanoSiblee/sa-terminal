#include "cmd.h"
using namespace cmd;
namespace {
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
}

SA_COMMAND("armor", CmdArmor, "<value>", nullptr);
