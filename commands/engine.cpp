#include "cmd.h"
using namespace cmd;
namespace {
    void CmdEngine(const Args & ) {
        if (CVehicle * v = RequireVehicle()) {
            v->bEngineOn = !v->bEngineOn;
            Ok(std::string("engine: ") + (v->bEngineOn ? "ON" : "OFF"));
        }
    }
}

SA_COMMAND("engine", CmdEngine, "", nullptr);
