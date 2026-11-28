#include "cmd.h"
#include "items.hpp"
using namespace cmd;
namespace {
    void CmdBody(const Args & a) {
        if (!a.Has(2)) {
            Usage("body <type> <index|off>   or   body <type> <texture> <model>");
            return;
        }
        const int type = ResolveBodyType(a[1]);
        if (type < 0) {
            Err("error: unknown body type (Tab lists them, or use 0-17)");
            return;
        }
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        if (p->m_nModelIndex != 0) {
            Err("error: clothes only work on the CJ model (changeme 0)");
            return;
        }
        const ClothTable t = GetClothTable(type);
        std::string tex, model;
        const std::string arg = ToLower(a[2]);
        if (arg == "off" || arg == "remove") {
            if (t.n) {
                tex = t.items[0].tex;
                model = t.items[0].model;
            }
        } else if (a.Has(3)) {
            for (std::string_view part : {
                a[2], a[3]
            })for (char c : part)if (!std::isalnum((unsigned char)c) && c != '_') {
                Err("error: invalid character in texture/model name");
                return;
            }
            tex = std::string(a[2]);
            model = std::string(a[3]);
        } else if (IsNumber(a[2])) {
            int idx;
            if (!t.n) {
                Err("error: no index list for this type yet - use: body <type> <texture> <model>");
                return;
            }
            if (!ParseInt(a[2], idx) || idx < 0 || idx >= (int)t.n) {
                Err("error: index must be 0-" + std::to_string(t.n - 1));
                return;
            }
            tex = t.items[idx].tex;
            model = t.items[idx].model;
        } else {
            Err("error: expected an index, 'off', or <texture> <model>");
            return;
        }
        const int th = tex.empty() ? 0 : (int)CKeyGen::GetUppercaseKey(tex.c_str());
        const int mh = model.empty() ? 0 : (int)CKeyGen::GetUppercaseKey(model.c_str());
        Command<Commands::GIVE_PLAYER_CLOTHES>(CWorld::PlayerInFocus, th, mh, type);
        Command<Commands::BUILD_PLAYER_MODEL>(CWorld::PlayerInFocus);
        Ok("body " + std::to_string(type) + " -> " + (tex.empty() ? std::string("removed") : tex + " / " + model));
    }
    void SuggestBody(const std::string & rest, size_t sp, SuggestResult & r) {
        const size_t sp2 = rest.find(' ');
        if (sp2 == std::string::npos) {
            const std::string n = Norm(rest);
            for (const auto &d : kBodyTypes)if (std::string_view(d.name).starts_with(n))r.items.push_back( {
                d.name, "type " + std::to_string(d.id)
            });
            r.completable = true;
        } else {
            const int type = ResolveBodyType(std::string_view(rest).substr(0, sp2));
            const std::string tail = rest.substr(sp2 + 1);
            if (type >= 0 && tail.find(' ') == std::string::npos) {
                r.regionStart = sp + 1 + sp2 + 1;
                if (std::string_view("off").starts_with(ToLower(tail)))r.items.push_back( {
                    "off", "take it off / default"
                });
                const ClothTable t = GetClothTable(type);
                for (size_t i = 0; i < t.n; ++i) {
                    const std::string idx = std::to_string(i);
                    if (std::string_view(idx).starts_with(tail))r.items.push_back( {
                        idx, std::string(t.items[i].tex) + " / " + t.items[i].model
                    });
                }
                r.completable = true;
            }
        }
        (void)sp;
    }
}

SA_COMMAND("body", CmdBody, "<type> <index|off>  or  <type> <texture> <model>", SuggestBody);
