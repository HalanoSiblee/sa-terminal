#include "cmd.h"
using namespace cmd;
namespace {
    void CmdBrightness(const Args & a) {
        float v;
        if (!ParseFloat(a[1], v)) {
            Usage("brightness <10-200>   (100 = default)");
            return;
        }
        if (v < 10.0f || v > 200.0f) {
            Err("error: brightness must be 10-200");
            return;
        }
        ReportGfx(GfxSetBrightness(v / 100.0f), "brightness -> " + std::to_string((int)v) + "%");
    }
}

SA_COMMAND("brightness", CmdBrightness, "<10-200>   (100 = default)", nullptr);
