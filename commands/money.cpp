#include "cmd.h"
using namespace cmd;
namespace {
    void CmdMoney(const Args & a) {
        std::string_view s = a[1];
        if (s.empty()) {
            Usage("money <amount | +amount | -amount>");
            return;
        }
        int mode = 0;
        if (s[0] == '+') {
            mode = 1;
            s.remove_prefix(1);
        } else if (s[0] == '-') {
            mode = -1;
            s.remove_prefix(1);
        }
        int amount;
        if (!ParseInt(s, amount) || amount < 0) {
            Err("error: invalid amount");
            return;
        }
        CPlayerInfo & info = CWorld::Players[CWorld::PlayerInFocus];
        int64_t v = (mode == 1) ? (int64_t)info.m_nMoney + amount : (mode == -1) ? (int64_t)info.m_nMoney - amount : amount;
        v = std::clamp<int64_t>(v, 0, INT32_MAX);
        info.m_nMoney = (int)v;
        Ok("money -> " + std::to_string((int)v));
    }
}

SA_COMMAND("money", CmdMoney, "<amount | +amount | -amount>", nullptr);
