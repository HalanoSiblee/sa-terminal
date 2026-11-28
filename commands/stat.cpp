#include "cmd.h"
#include "items.hpp"
using namespace cmd;
namespace {
    void CmdStat(const Args & a) {
        if (!a.Has(1)) {
            Usage("stat <name|id> [value]   (no value = show it)");
            return;
        }
        const int id = ResolveStat(a[1]);
        if (id < 0) {
            Err("error: unknown stat (Tab lists names, ids are 0-342)");
            return;
        }
        if (!a.Has(2)) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "stat %d = %.1f", id, (double)CStats::GetStatValue((unsigned short)id));
            Ok(buf);
            return;
        }
        float v;
        if (!ParseFloat(a[2], v) || v < 0.0f) {
            Err("error: value must be a number >= 0");
            return;
        }
        v = std::min(v, IsSkillStat(id) ? 1000.0f : 99999999.0f);
        CStats::SetStatValue((unsigned short)id, v);
        if (CPlayerPed * p = FindPlayerPed(0)) {
            if (id == 24)p->m_fMaxHealth = v / 5.69f;
            if ((id == 21 || id == 23 || id == 25) && p->m_nModelIndex == 0)CClothes::RebuildPlayer(p, false);
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), "stat %d -> %.1f", id, (double)v);
        Ok(buf);
    }
    void SuggestStat(const std::string & rest, size_t sp, SuggestResult & r) {
        if (rest.find(' ') == std::string::npos) {
            const std::string n = Norm(rest);
            for (const auto &d : kStats)if (std::string_view(d.name).starts_with(n))r.items.push_back( {
                d.name, "id " + std::to_string(d.id)
            });
            r.completable = true;
        }
        (void)sp;
    }
}

SA_COMMAND("stat", CmdStat, "<name|id> [value]   (no value = show it)", SuggestStat);
