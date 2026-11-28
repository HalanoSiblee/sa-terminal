#include "cmd.h"
using namespace cmd;
namespace {
    void CmdHue(const Args & a) {
        if (a.Has(1) && ToLower(a[1]) == "off") {
            ReportGfx(GfxSetHue(0.0f, 0.0f), "hue tint off");
            return;
        }
        float deg;
        if (!ParseFloat(a[1], deg)) {
            Usage("hue <0-360 | off> [strength 0-100]");
            return;
        }
        if (deg < 0.0f || deg > 360.0f) {
            Err("error: hue must be 0-360");
            return;
        }
        float strength = 40.0f;
        if (a.Has(2) && (!ParseFloat(a[2], strength) || strength < 0.0f || strength > 100.0f)) {
            Err("error: strength must be 0-100");
            return;
        }
        ReportGfx(GfxSetHue(deg, strength / 100.0f), "hue -> " + std::to_string((int)deg) + " deg, strength " + std::to_string((int)strength) + "%");
    }
    void SuggestHue(const std::string & rest, size_t sp, SuggestResult & r) {
        if (rest.find(' ') == std::string::npos && std::string_view("off").starts_with(ToLower(rest)))r.items.push_back( {
            "off", "remove tint"
        });
        r.completable = true;
        (void)sp;
    }
}

SA_COMMAND("hue", CmdHue, "<0-360 | off> [strength 0-100]", SuggestHue);
