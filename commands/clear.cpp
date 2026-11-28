#include "cmd.h"
using namespace cmd;
namespace {
    void CmdClear(const Args & ) {
        gKeepOpen = true;
        gHistory.clear();
    }
}

SA_COMMAND("clear", CmdClear, "", nullptr);
