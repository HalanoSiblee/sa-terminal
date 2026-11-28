#include "cmd.h"
using namespace cmd;
namespace {
    void CmdXyz(const Args & ) {
        CPlayerPed * p = RequirePlayer(kAllowVehicle | kAllowDead);
        if (!p)return;
        CVehicle * veh = GetPlayerVehicle();
        CVector pos = veh ? veh->GetPosition() : p->GetPosition();
        float rad = p->m_fHeadingCurrent;
        if (veh && veh->m_matrix)rad = std::atan2( -veh->m_matrix->up.x, veh->m_matrix->up.y);
        float deg = rad * 57.29577951f;
        deg = std::fmod(deg, 360.0f);
        if (deg < 0.0f)deg += 360.0f;
        char line[160];
        std::snprintf(line, sizeof(line), "x=%.3f  y=%.3f  z=%.3f  angle=%.1f", (double)pos.x, (double)pos.y, (double)pos.z, (double)deg);
        Ok(line);
        if (FILE *f = std::fopen("saterm.log", "a")) {
            const std::time_t now = std::time(nullptr);
            char stamp[32] = "";
            if (const std::tm * tm = std::localtime( &now))std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", tm);
            std::fprintf(f, "[%s] %s%s\n", stamp, line, veh ? "  (in vehicle)" : "");
            std::fclose(f);
        } else {
            Err("warning: could not write saterm.log");
        }
    }
}

SA_COMMAND("xyz", CmdXyz, "", nullptr);
