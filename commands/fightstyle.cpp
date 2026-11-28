#include "cmd.h"
using namespace cmd;
namespace {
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
}

SA_COMMAND("fightstyle", CmdFightStyle, "<4-16>", nullptr);
