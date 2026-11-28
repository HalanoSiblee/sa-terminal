#include "cmd.h"
using namespace cmd;
namespace {
    void CmdLock(const Args & ) {
        if (CVehicle * v = RequireVehicle()) {
            v->bIsLocked = !v->bIsLocked;
            Ok(std::string("vehicle locked: ") + (v->bIsLocked ? "ON" : "OFF"));
        }
    }
}

SA_COMMAND("lock", CmdLock, "", nullptr);
