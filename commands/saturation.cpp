#include "cmd.h"
using namespace cmd;
namespace {
    void CmdSaturation(const Args & a) {
        float v;
        if (!ParseFloat(a[1], v)) {
            Usage("saturation <0-300>   (100 = default, 0 = black & white)");
            return;
        }
        if (v < 0.0f || v > 300.0f) {
            Err("error: saturation must be 0-300");
            return;
        }
        SetSaturation(v / 100.0f);
        Ok("saturation -> " + std::to_string((int)v) + "%" + (v == 100.0f ? "" : "  (small post-process pass while active)"));
    }
}

SA_COMMAND("saturation", CmdSaturation, "<0-300>   (100 = default)", nullptr);
