#include "cmd.h"
using namespace cmd;
namespace {
    template < class V > bool FixBody(V & v) {
        bool did = false;
        if constexpr(requires {
            v.Fix();
        }) {
            v.Fix();
            did = true;
        }
        if constexpr(requires {
            v.FixTyres();
        })v.FixTyres();
        return did;
    }
    void CmdRepair(const Args & ) {
        CVehicle * v = RequireVehicle();
        if (!v)return;
        const bool body = FixBody( *v);
        v->m_fHealth = 1000.0f;
        Ok(body ? "vehicle repaired" : "vehicle health restored (body-repair API not found in this SDK)");
    }
}

SA_COMMAND("repair", CmdRepair, "   (fix the current vehicle)", nullptr);
