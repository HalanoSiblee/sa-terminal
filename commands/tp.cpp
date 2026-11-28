#include "cmd.h"
using namespace cmd;
namespace {
    template < class E > void ForceOutside(E & e) {
        if constexpr(requires {
            e.m_nAreaCode = 0;
        })e.m_nAreaCode = 0;
    }
    template < class E > void StopMoving(E & e) {
        if constexpr(requires {
            e.m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        })e.m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        if constexpr(requires {
            e.m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        })e.m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    }
    template < class G = CGame > void LeaveInterior() {
        if constexpr(requires {
            G::currArea;
        }) {
            if (G::currArea != 0)Command<Commands::SET_AREA_VISIBLE>(0);
        }
    }
    void CmdTp(const Args & a) {
        float x, y, z = 0.0f;
        if (!ParseFloat(a[1], x) || !ParseFloat(a[2], y)) {
            Usage("tp <x> <y> [z]");
            return;
        }
        if (std::fabs(x) > kWorldLimit || std::fabs(y) > kWorldLimit) {
            Err("error: coords outside the map");
            return;
        }
        if (a.Has(3) && (!ParseFloat(a[3], z) || z < -100.0f || z > 1000.0f)) {
            Err("error: invalid z");
            return;
        }
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        CVehicle * v = GetPlayerVehicle();
        LeaveInterior();
        Command<Commands::LOAD_SCENE>(x, y, a.Has(3) ? z : 50.0f);
        if (!a.Has(3)) {
            float gz = 0.0f;
            Command<Commands::GET_GROUND_Z_FOR_3D_COORD>(x, y, 1000.0f, &gz);
            if (gz < 1.0f) {
                Err("error: no ground at those coordinates (try adding a z value)");
                return;
            }
            z = gz;
        }
        if (v) {
            Command<Commands::SET_CAR_COORDINATES>(CPools::GetVehicleRef(v), x, y, z);
            StopMoving( *v);
            ForceOutside( *v);
        } else {
            Command<Commands::SET_CHAR_COORDINATES>(CPools::GetPedRef(p), x, y, z);
            StopMoving( *p);
        }
        ForceOutside( *p);
        Command<Commands::RESTORE_CAMERA_JUMPCUT>();
        char buf[64];
        std::snprintf(buf, sizeof(buf), "teleported -> %.1f, %.1f, %.1f", x, y, z);
        Ok(buf);
    }
}

SA_COMMAND("tp", CmdTp, "<x> <y> [z]", nullptr);
