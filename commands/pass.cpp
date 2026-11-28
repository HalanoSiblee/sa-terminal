#include "cmd.h"
using namespace cmd;
namespace {
    constexpr float kPassRange = 60.0f;
    template < class Pool > CVehicle * NearestVehicle(Pool * pool, const CVector & from, float maxDist, float &outDist) {
        if constexpr(requires {
            pool->GetSize(); pool->GetAt(0);
        }) {
            CVehicle * best = nullptr;
            float bestD = maxDist;
            for (int i = 0; i < (int)pool->GetSize(); ++i) {
                CVehicle * v = pool->GetAt(i);
                if (!v || v->m_fHealth <= 0.0f)continue;
                const int m = (int)v->m_nModelIndex;
                if (m == 537 || m == 538 || m == 569 || m == 570 || m == 590)continue;
                const CVector pos = v->GetPosition();
                const float dx = pos.x - from.x, dy = pos.y - from.y, dz = pos.z - from.z;
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (d < bestD) {
                    bestD = d;
                    best = v;
                }
            }
            outDist = bestD;
            return best;
        } else {
            outDist = maxDist;
            return nullptr;
        }
    }
    template < class V > int FreePassengerSeat(V & v) {
        if constexpr(requires {
            v.m_apPassengers[0]; v.m_nMaxPassengers;
        }) {
            for (int i = 0; i < (int)v.m_nMaxPassengers && i < 8; ++i)if (!v.m_apPassengers[i])return i;
            return -1;
        } else return 0;
    }
    void CmdPass(const Args & a) {
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        float dist = 0.0f;
        CVehicle * v = NearestVehicle(CPools::ms_pVehiclePool, p->GetPosition(), kPassRange, dist);
        if (!v) {
            Err("error: no vehicle within 60 m");
            return;
        }
        const int seat = FreePassengerSeat( *v);
        if (seat < 0) {
            Err("error: the nearest vehicle has no free passenger seat");
            return;
        }
        const int ped = CPools::GetPedRef(p), car = CPools::GetVehicleRef(v);
        char buf[96];
        if (a.Has(1) && (a[1] == "warp" || a[1] == "now")) {
            Command<Commands::WARP_CHAR_INTO_CAR_AS_PASSENGER>(ped, car, seat);
            std::snprintf(buf, sizeof(buf), "entered vehicle model %d as passenger (seat %d)", (int)v->m_nModelIndex, seat);
        } else {
            Command<Commands::TASK_ENTER_CAR_AS_PASSENGER>(ped, car, 10000, seat);
            std::snprintf(buf, sizeof(buf), "entering vehicle model %d (%.0f m away), seat %d", (int)v->m_nModelIndex, (double)dist, seat);
        }
        Ok(buf);
    }
    void SuggestPass(const std::string & rest, size_t, SuggestResult & r) {
        if (rest.find(' ') == std::string::npos && std::string_view("warp").starts_with(ToLower(rest)))r.items.push_back( {
            "warp", "get in instantly"
        });
        r.completable = true;
    }
}

SA_COMMAND("pass", CmdPass, "[warp]   (enter nearest vehicle as passenger)", SuggestPass);
