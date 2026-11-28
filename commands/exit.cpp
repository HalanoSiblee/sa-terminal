#include "cmd.h"
using namespace cmd;
namespace {
    void CmdExit(const Args & ) {
        GfxShutdown();
        Ok("Exiting game...");
        RsGlobal.quit = true;
    }
}

SA_COMMAND("exit", CmdExit, "", nullptr);
