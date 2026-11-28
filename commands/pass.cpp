#include "cmd.h"
#include "CCarEnterExit.h"
#include "CModelInfo.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <string_view>
using namespace cmd;
namespace {
    constexpr float kPassRange = 60.0f;
    inline bool IsUnsupportedVehicle(const CVehicle & v) {
        switch (v.m_nModelIndex) {
            case 537:
            case 538:
            case 569:
            case 570:
            case 590:
            case 449:
            case 441:
            case 464:
            case 465:
            case 501:
            case 564:
            case 594:
                return true;
            default:
                break;
        }
        if (v.m_fHealth <= 0.0f || v.m_eDoorLock == DOORLOCK_LOCKED || v.m_eDoorLock == DOORLOCK_LOCKED_PLAYER_INSIDE)return true;
        return false;
    }
    inline int FindAvailablePassengerSeat(CVehicle & v, int preferredSeat = -1) {
        const int maxSeats = std::min<int>(v.m_nMaxPassengers, 8);
        if (maxSeats <= 0)return -1;
        auto isSeatValidAndFree = [ & ](int seatIdx)->bool {
            if (seatIdx < 0 || seatIdx >= maxSeats)return false;
            if (v.m_apPassengers[seatIdx] != nullptr)return false;
            return CCarEnterExit::ComputeTargetDoorToEnterAsPassenger( &v, seatIdx) >= 0;
        };
        if (preferredSeat >= 0) {
            return isSeatValidAndFree(preferredSeat) ? preferredSeat : -1;
        }
        for (int i = 0; i < maxSeats; ++i) {
            if (isSeatValidAndFree(i))return i;
        }
        return -1;
    }
    CVehicle * FindNearestPassengerVehicle(const CVector & origin, float maxDist, int preferredSeat, float &outDist, int &outSeat) {
        auto *pool = CPools::ms_pVehiclePool;
        if (!pool)return nullptr;
        CVehicle * bestVeh = nullptr;
        float bestDistSq = maxDist * maxDist;
        outSeat = -1;
        for (int i = pool->m_nSize; i-- > 0; ) {
            CVehicle * v = pool->GetAt(i);
            if (!v)continue;
            const CVector & pos = v->GetPosition();
            const float dx = pos.x - origin.x;
            const float dy = pos.y - origin.y;
            const float dz = pos.z - origin.z;
            const float distSq = dx * dx + dy * dy + dz * dz;
            if (distSq >= bestDistSq || IsUnsupportedVehicle( *v))continue;
            const int seat = FindAvailablePassengerSeat( *v, preferredSeat);
            if (seat < 0)continue;
            bestDistSq = distSq;
            bestVeh = v;
            outSeat = seat;
        }
        outDist = bestVeh ? std::sqrt(bestDistSq) : maxDist;
        return bestVeh;
    }
    inline bool TryParseSeat(std::string_view sv, int &outSeat) {
        int val = -1;
        auto[ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
        if (ec == std::errc() && ptr == sv.data() + sv.size() && val >= 0 && val < 8) {
            outSeat = val;
            return true;
        }
        return false;
    }
    void CmdPass(const Args & a) {
        CPlayerPed * player = RequirePlayer();
        if (!player)return;
        if (player->bInVehicle) {
            Err("error: you are already in a vehicle");
            return;
        }
        bool instantWarp = false;
        int preferredSeat = -1;
        for (int i = 1; a.Has(i); ++i) {
            std::string arg = ToLower(a[i]);
            if (arg == "warp" || arg == "now") {
                instantWarp = true;
            } else if (!TryParseSeat(arg, preferredSeat)) {
                Err("usage: /pass [seat 0-7] [warp]");
                return;
            }
        }
        float dist = 0.0f;
        int seat = -1;
        CVehicle * veh = FindNearestPassengerVehicle(player->GetPosition(), kPassRange, preferredSeat, dist, seat);
        if (!veh) {
            char msg[128];
            if (preferredSeat >= 0)std::snprintf(msg, sizeof(msg), "error: no nearby vehicle with free passenger seat %d", preferredSeat);
            else std::snprintf(msg, sizeof(msg), "error: no enterable vehicle with a free passenger seat within %.0f m", (double)kPassRange);
            Err(msg);
            return;
        }
        const int pedHandle = CPools::GetPedRef(player);
        const int vehHandle = CPools::GetVehicleRef(veh);
        Command<Commands::CLEAR_CHAR_TASKS>(pedHandle);
        char buf[128];
        if (instantWarp) {
            Command<Commands::WARP_CHAR_INTO_CAR_AS_PASSENGER>(pedHandle, vehHandle, seat);
            std::snprintf(buf, sizeof(buf), "warped into model %d (seat %d)", (int)veh->m_nModelIndex, seat);
        } else {
            Command<Commands::TASK_ENTER_CAR_AS_PASSENGER>(pedHandle, vehHandle, 15000, seat);
            std::snprintf(buf, sizeof(buf), "entering model %d as passenger (seat %d, %.1f m away)", (int)veh->m_nModelIndex, seat, (double)dist);
        }
        Ok(buf);
    }
    void SuggestPass(const std::string & rest, size_t, SuggestResult & r) {
        std::string lower = ToLower(rest);
        if (lower.find(' ') == std::string::npos) {
            if (std::string_view("warp").starts_with(lower))r.items.push_back( {
                "warp", "teleport directly into passenger seat"
            });
            if (lower.empty()) {
                r.items.push_back( {
                    "0", "front passenger seat"
                });
                r.items.push_back( {
                    "1", "rear left seat"
                });
                r.items.push_back( {
                    "2", "rear right seat"
                });
            }
        }
        r.completable = true;
    }
}

SA_COMMAND("pass", CmdPass, "[seat] [warp]   (enter nearest vehicle as passenger)", SuggestPass);
