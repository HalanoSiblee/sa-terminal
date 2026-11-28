#include "cmd.h"
using namespace cmd;
namespace {
    void CmdLight(const Args & ) {
        if (CVehicle * v = RequireVehicle()) {
            v->bLightsOn = !v->bLightsOn;
            Ok(std::string("lights: ") + (v->bLightsOn ? "ON" : "OFF"));
        }
    }
}

SA_COMMAND("light", CmdLight, "", nullptr);
