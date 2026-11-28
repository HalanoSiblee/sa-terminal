#include "cmd.h"
using namespace cmd;
namespace {
    constexpr int kDoorNode[6] = {
        9, 18, 16, 12, 17, 13
    };
    bool DoorAvailable(CVehicle * v, int door) {
        return v->IsComponentPresent(kDoorNode[door]) && !v->IsDoorMissing((eDoors)door);
    }
    void CmdDoor(const Args & a) {
        int d;
        if (!ParseInt(a[1], d) || d < -1 || d > 5) {
            Usage("door <0-5 or -1 for all>");
            return;
        }
        CVehicle * v = RequireVehicle();
        if (!v)return;
        CPlayerPed * p = FindPlayerPed(0);
        if (d == -1) {
            static bool allOpen = false;
            allOpen = !allOpen;
            for (int i = 0; i <= 5; ++i) {
                if (DoorAvailable(v, i)) {
                    v->OpenDoor(p, kDoorNode[i], (eDoors)i, allOpen ? 1.0f : 0.0f, true);
                }
            }
            Ok(allOpen ? "opened all doors" : "closed all doors");
        } else {
            if (!DoorAvailable(v, d)) {
                Err("error: this vehicle has no such door");
                return;
            }
            bool isClosed = v->IsDoorClosed((eDoors)d);
            v->OpenDoor(p, kDoorNode[d], (eDoors)d, isClosed ? 1.0f : 0.0f, true);
            Ok(isClosed ? "opened door " + std::to_string(d) : "closed door " + std::to_string(d));
        }
    }
    void SuggestDoor(const std::string & rest, size_t sp, SuggestResult & r) {
        if (rest.find(' ') == std::string::npos) {
            static constexpr const char *kDoors[][2] = {
                {
                    "-1", "all doors"
                }, {
                    "0", "bonnet"
                }, {
                    "1", "boot"
                }, {
                    "2", "front left"
                }, {
                    "3", "front right"
                }, {
                    "4", "rear left"
                }, {
                    "5", "rear right"
                },
            };
            for (const auto &d : kDoors)if (std::string_view(d[0]).starts_with(rest))r.items.push_back( {
                d[0], d[1]
            });
            r.completable = true;
        }
        (void)sp;
    }
}

SA_COMMAND("door", CmdDoor, "<0-5 | -1 = all>", SuggestDoor);
