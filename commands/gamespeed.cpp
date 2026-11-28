#include "cmd.h"
using namespace cmd;
namespace {
    void CmdGameSpeed(const Args & a) {
        float s;
        if (!ParseFloat(a[1], s)) {
            Usage("gamespeed <0.0 - 1.0>");
            return;
        }
        s = std::clamp(s, 0.0f, 1.0f);
        CTimer::ms_fTimeScale = s;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "game speed -> %.2f", s);
        Ok(buf);
    }
}

SA_COMMAND("gamespeed", CmdGameSpeed, "<0.0 - 1.0>", nullptr);
