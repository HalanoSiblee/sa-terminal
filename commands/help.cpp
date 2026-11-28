#include "cmd.h"
using namespace cmd;
namespace {
    void CmdHelp(const Args & ) {
        gKeepOpen = true;
        AddToHistory("--- COMMANDS (type a command + space for options, Tab completes) ---", kColGreen);
        std::string line;
        for (const CmdInfo & c : AllCommands()) {
            if (c.alias)continue;
            if (!line.empty() && line.size() + c.name.size() + 3 > 78) {
                AddToHistory(line, kColGreen);
                line.clear();
            }
            if (!line.empty())line += " / ";
            line += c.name;
        }
        if (!line.empty())AddToHistory(line, kColGreen);
    }
}

SA_COMMAND("help", CmdHelp, "", nullptr);
