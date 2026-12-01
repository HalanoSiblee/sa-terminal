#include "cmd.h"
#include "CRadar.h"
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
    // map waypoint -> x, y (needs the menu's target-blip index and the radar trace array)
    template < class M, class R > bool WaypointXY(M & menu, R * trace, float & x, float & y) {
        if constexpr(requires {
            menu.m_nTargetBlipIndex;
            trace[0].m_vecPos;
        }) {
            const unsigned handle = (unsigned)menu.m_nTargetBlipIndex;
            const unsigned idx = handle & 0xFFFF;
            if (!handle || idx >= 175)return false;
            const CVector pos = trace[idx].m_vecPos;
            x = pos.x;
            y = pos.y;
            return true;
        } else return false;
    }
    void SuggestTp(const std::string & rest, size_t, SuggestResult & r) {
        if (rest.find(' ') != std::string::npos)return;
        if (std::string_view("wp").starts_with(ToLower(rest)))r.items.push_back( {
            "wp", "teleport to the map waypoint"
        });
        r.completable = true;
    }
    void CmdTp(const Args & a) {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        const bool wp = a.Has(1) && Norm(a[1]) == "wp";
        const bool hasZ = !wp && a.Has(3);
        if (wp) {
            if (!WaypointXY(FrontEndMenuManager, CRadar::ms_RadarTrace, x, y)) {
                Err("error: no map waypoint set (or the waypoint API wasn't found in this SDK build)");
                return;
            }
        } else if (!ParseFloat(a[1], x) || !ParseFloat(a[2], y)) {
            Usage("tp <x> <y> [z]   or   tp wp");
            return;
        }
        if (std::fabs(x) > kWorldLimit || std::fabs(y) > kWorldLimit) {
            Err("error: coords outside the map");
            return;
        }
        if (hasZ && (!ParseFloat(a[3], z) || z < -100.0f || z > 1000.0f)) {
            Err("error: invalid z");
            return;
        }
        CPlayerPed * p = RequirePlayer(kAllowVehicle);
        if (!p)return;
        CVehicle * v = GetPlayerVehicle();
        LeaveInterior();
        Command<Commands::LOAD_SCENE>(x, y, hasZ ? z : 50.0f);
        if (!hasZ) {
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

SA_COMMAND("tp", CmdTp, "<x> <y> [z] | wp", SuggestTp);
