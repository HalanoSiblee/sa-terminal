#include "cmd.h"
using namespace cmd;
namespace {
    void CmdGfxReset(const Args & ) {
        GfxReset();
        SetSaturation(1.0f);
        Ok("brightness / gamma / hue / saturation reset");
    }
}

SA_COMMAND("gfxreset", CmdGfxReset, "", nullptr);
