#include "cmd.h"
#include "items.hpp"
using namespace cmd;
namespace {
    bool ApplyVehicleMod(CVehicle * v, int id) {
        if (!HasModelInfo(id))return false;
        if (!ModelLoaded(id)) {
            CStreaming::RequestModel(id, GAME_REQUIRED);
            CStreaming::LoadAllRequestedModels(false);
        }
        if (!ModelLoaded(id))return false;
        v->AddVehicleUpgrade(id);
        CStreaming::SetModelIsDeletable(id);
        return true;
    }
    void CmdVmod(const Args & a) {
        if (!a.Has(1)) {
            Usage("vmod <nitro|wheels|hydraulics|stereo|add|remove> [arg]");
            return;
        }
        const std::string sub = Norm(a[1]);
        std::vector<int> ids;
        bool remove = false;
        std::string what;
        if (sub == "nitro") {
            const std::string arg = a.Has(2) ? Norm(a[2]) : std::string("10");
            if (arg == "off" || arg == "remove") {
                remove = true;
                for (const auto &n : kNitroMods)ids.push_back(n.id);
                what = "nitro";
            } else {
                for (const auto &n : kNitroMods)if (arg == n.name)ids.push_back(n.id);
                if (ids.empty()) {
                    Usage("vmod nitro <2|5|10|off>");
                    return;
                }
                what = "nitro x" + arg;
            }
        } else if (sub == "wheels" || sub == "wheel") {
            if (!a.Has(2)) {
                Usage("vmod wheels <name|id>   (Tab lists the names)");
                return;
            }
            int id = -1;
            if (IsNumber(a[2])) {
                if (!ParseInt(a[2], id) || !IsWheelModId(id))id = -1;
            } else {
                const std::string n = Norm(a[2]);
                for (const auto &w : kWheelMods)if (n == w.name)id = w.id;
            }
            if (id < 0) {
                Err("error: unknown wheels (Tab after 'vmod wheels ' lists them)");
                return;
            }
            ids.push_back(id);
            what = "wheels " + std::string(a[2]);
        } else if (sub == "hydraulics" || sub == "hydro") {
            ids.push_back(1087);
            what = "hydraulics";
        } else if (sub == "stereo") {
            ids.push_back(1086);
            what = "stereo";
        } else if (sub == "add" || sub == "remove") {
            int id;
            if (!ParseInt(a[2], id) || id < kFirstVehMod || id > kLastVehMod) {
                Usage("vmod add|remove <component id 1000-1193>");
                return;
            }
            remove = sub == "remove";
            ids.push_back(id);
            what = "component " + std::to_string(id);
        } else {
            Err("error: unknown vmod option (Tab after 'vmod ' lists them)");
            return;
        }
        CVehicle * v = RequireVehicle();
        if (!v)return;
        if (remove) {
            for (int id : ids)v->RemoveVehicleUpgrade(id);
            Ok("removed " + what);
            return;
        }
        for (int id : ids) {
            if (!ApplyVehicleMod(v, id)) {
                Err("error: component " + std::to_string(id) + " could not be loaded");
                return;
            }
        }
        Ok("added " + what);
    }
    void SuggestVmod(const std::string & rest, size_t sp, SuggestResult & r) {
        const size_t sp2 = rest.find(' ');
        if (sp2 == std::string::npos) {
            const std::string pre = Norm(rest);
            for (const auto &d : kVmodSubs)if (std::string_view(d.name).starts_with(pre))r.items.push_back( {
                d.name, d.desc
            });
            r.completable = true;
        } else if (rest.find(' ', sp2 + 1) == std::string::npos) {
            const std::string sub = Norm(rest.substr(0, sp2));
            const std::string pre = Norm(rest.substr(sp2 + 1));
            r.regionStart = sp + 1 + sp2 + 1;
            if (sub == "wheels" || sub == "wheel") {
                for (const auto &w : kWheelMods)if (std::string_view(w.name).starts_with(pre))r.items.push_back( {
                    w.name, "id " + std::to_string(w.id)
                });
            } else if (sub == "nitro") {
                for (const auto &n : kNitroMods)if (std::string_view(n.name).starts_with(pre))r.items.push_back( {
                    n.name, std::string("x") + n.name
                });
                if (std::string_view("off").starts_with(pre))r.items.push_back( {
                    "off", "remove nitro"
                });
            }
            r.completable = true;
        }
        (void)sp;
    }
}

SA_COMMAND("vmod", CmdVmod, "<nitro|wheels|hydraulics|stereo|add|remove> [arg]", SuggestVmod);
