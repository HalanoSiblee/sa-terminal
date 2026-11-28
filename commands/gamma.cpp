#include "cmd.h"
using namespace cmd;
namespace {
    void CmdGamma(const Args & a) {
        float v;
        if (!ParseFloat(a[1], v)) {
            Usage("gamma <0.4-2.5>   (1.0 = default)");
            return;
        }
        if (v < 0.4f || v > 2.5f) {
            Err("error: gamma must be 0.4-2.5");
            return;
        }
        char buf[48];
        std::snprintf(buf, sizeof(buf), "gamma -> %.2f", v);
        ReportGfx(GfxSetGamma(v), buf);
    }
}

SA_COMMAND("gamma", CmdGamma, "<0.4-2.5>   (1.0 = default)", nullptr);
