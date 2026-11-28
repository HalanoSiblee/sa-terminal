#include "cmd.h"
using namespace cmd;
namespace {
    void CmdWeather(const Args & a) {
        int id;
        if (!ParseInt(a[1], id)) {
            Usage("weather <0-22>");
            return;
        }
        if (id < 0 || id >= kWeatherCount) {
            Err("error: weather id must be 0-22");
            return;
        }
        CWeather::ForceWeatherNow((short)id);
        Ok("weather -> " + std::to_string(id));
    }
}

SA_COMMAND("weather", CmdWeather, "<0-22>", nullptr);
