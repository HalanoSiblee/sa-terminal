#include "cmd.h"
using namespace cmd;
namespace {
    void CmdTime(const Args & a) {
        int h;
        if (!ParseInt(a[1], h)) {
            Usage("time <0-23>");
            return;
        }
        h = std::clamp(h, 0, 23);
        CClock::SetGameClock((unsigned char)h, 0, CClock::ms_nGameClockDays);
        Ok("time -> " + std::to_string(h) + ":00");
    }
}

SA_COMMAND("time", CmdTime, "<0-23>", nullptr);
