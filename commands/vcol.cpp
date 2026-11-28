#include "cmd.h"
using namespace cmd;
namespace {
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
}

SA_COMMAND("vcol", CmdVcol, "<primary> <secondary> [tertiary] [quaternary]   (0-126)", nullptr);
