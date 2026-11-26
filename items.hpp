// items.hpp - "item" style commands: body (clothes), stat and vmod (vehicle mods).
//
// NOT a standalone header: it is included ONCE from commands.cpp, INSIDE the
// anonymous namespace, right after the shared helpers it relies on:
//   Args, Ok, Err, Usage, Norm, RequirePlayer, RequireVehicle,
//   HasModelInfo, ModelLoaded, kAllowVehicle / kAllowDead.
// body and stat are moved here unchanged; vmod is new.
#pragma once

    struct StatDef {
        const char *name;
        int id;
    };
    constexpr StatDef kStats[] = {
        {
            "fat", 21
        }, {
            "stamina", 22
        }, {
            "muscle", 23
        }, {
            "maxhealth", 24
        }, {
            "sexappeal", 25
        }, {
            "respect", 68
        }, {
            "pistol", 69
        }, {
            "silenced", 70
        }, {
            "deagle", 71
        }, {
            "shotgun", 72
        }, {
            "sawnoff", 73
        }, {
            "spas12", 74
        }, {
            "uzi", 75
        }, {
            "mp5", 76
        }, {
            "ak47", 77
        }, {
            "m4", 78
        }, {
            "rifle", 79
        }, {
            "appearance", 80
        }, {
            "gambling", 81
        }, {
            "deaths", 120
        }, {
            "kills", 121
        }, {
            "busted", 133
        }, {
            "days", 134
        }, {
            "cheated", 137
        }, {
            "driving", 160
        }, {
            "photos", 166
        }, {
            "flying", 223
        }, {
            "lung", 225
        }, {
            "bike", 229
        }, {
            "cycling", 230
        }, {
            "luck", 233
        }, {
            "horseshoes", 241
        }, {
            "oysters", 243
        }, {
            "calories", 245
        }, {
            "playtime", 320
        }, {
            "packages", 321
        }, {
            "tags", 322
        },
    };
    constexpr int kMaxStatId = 342;
    int ResolveStat(std::string_view s) {
        if (IsNumber(s)) {
            int id;
            return (ParseInt(s, id) && id >= 0 && id <= kMaxStatId) ? id : -1;
        }
        const std::string n = Norm(s);
        for (const auto &d : kStats)if (n == d.name)return d.id;
        return -1;
    }
    bool IsSkillStat(int id) {
        return (id >= 21 && id <= 25) || (id >= 69 && id <= 81) || id == 160 || id == 223 || id == 225 || id == 229 || id == 230;
    }
    struct ClothDef {
        const char *tex;
        const char *model;
    };
    struct ClothTable {
        const ClothDef * items;
        size_t n;
    };
    constexpr ClothDef kShirts[] = {
        {
            "player_torso", "torso"
        }, {
            "vestblack", "vest"
        }, {
            "vest", "vest"
        }, {
            "tshirt2horiz", "tshirt2"
        }, {
            "tshirtwhite", "tshirt"
        }, {
            "tshirtilovels", "tshirt"
        }, {
            "tshirtblunts", "tshirt"
        }, {
            "shirtbplaid", "shirtb"
        }, {
            "shirtbcheck", "shirtb"
        }, {
            "field", "field"
        }, {
            "tshirterisyell", "tshirt"
        }, {
            "tshirterisorn", "tshirt"
        }, {
            "trackytop2eris", "trackytop1"
        }, {
            "bbjackrim", "bbjack"
        }, {
            "bballjackrstar", "bbjack"
        }, {
            "baskballdrib", "baskball"
        }, {
            "baskballrim", "baskball"
        }, {
            "sixtyniners", "tshirt"
        }, {
            "bandits", "baseball"
        }, {
            "tshirtprored", "tshirt"
        }, {
            "tshirtproblk", "tshirt"
        }, {
            "trackytop1pro", "trackytop1"
        }, {
            "hockeytop", "sweat"
        }, {
            "bbjersey", "sleevt"
        }, {
            "shellsuit", "trackytop1"
        }, {
            "tshirtheatwht", "tshirt"
        }, {
            "tshirtbobomonk", "tshirt"
        }, {
            "tshirtbobored", "tshirt"
        }, {
            "tshirtbase5", "tshirt"
        }, {
            "tshirtsuburb", "tshirt"
        }, {
            "hoodyamerc", "hoodya"
        }, {
            "hoodyabase5", "hoodya"
        }, {
            "hoodyarockstar", "hoodya"
        }, {
            "wcoatblue", "wcoat"
        }, {
            "coach", "coach"
        }, {
            "coachsemi", "coach"
        }, {
            "sweatrstar", "sweat"
        }, {
            "hoodyAblue", "hoodyA"
        }, {
            "hoodyAblack", "hoodyA"
        }, {
            "hoodyAgreen", "hoodyA"
        }, {
            "sleevtbrown", "sleevt"
        }, {
            "shirtablue", "shirta"
        }, {
            "shirtayellow", "shirta"
        }, {
            "shirtagrey", "shirta"
        }, {
            "shirtbgang", "shirtb"
        }, {
            "tshirtzipcrm", "tshirt"
        }, {
            "tshirtzipgry", "tshirt"
        }, {
            "denimfade", "denim"
        }, {
            "bowling", "hawaii"
        }, {
            "hoodjackbeige", "hoodjack"
        }, {
            "baskballloc", "baskball"
        }, {
            "tshirtlocgrey", "tshirt"
        }, {
            "tshirtmaddgrey", "tshirt"
        }, {
            "tshirtmaddgrn", "tshirt"
        }, {
            "suit1grey", "suit1"
        }, {
            "suit1blk", "suit1"
        }, {
            "leather", "leather"
        }, {
            "painter", "painter"
        }, {
            "hawaiiwht", "hawaii"
        }, {
            "hawaiired", "hawaii"
        }, {
            "sportjack", "trackytop1"
        }, {
            "suit1red", "suit1"
        }, {
            "suit1blue", "suit1"
        }, {
            "suit1yellow", "suit1"
        }, {
            "suit2grn", "suit2"
        }, {
            "tuxedo", "suit2"
        }, {
            "suit1gang", "suit1"
        }, {
            "letter", "sleevt"
        },
    };
    constexpr ClothDef kHeads[] = {
        {
            "player_face", "head"
        }, {
            "hairblond", "head"
        }, {
            "hairred", "head"
        }, {
            "hairblue", "head"
        }, {
            "hairgreen", "head"
        }, {
            "hairpink", "head"
        }, {
            "bald", "head"
        }, {
            "baldbeard", "head"
        }, {
            "baldtash", "head"
        }, {
            "baldgoatee", "head"
        }, {
            "highfade", "head"
        }, {
            "highafro", "highafro"
        }, {
            "wedge", "wedge"
        }, {
            "slope", "slope"
        }, {
            "jhericurl", "jheri"
        }, {
            "cornrows", "cornrows"
        }, {
            "cornrowsb", "cornrows"
        }, {
            "tramline", "tramline"
        }, {
            "groovecut", "groovecut"
        }, {
            "mohawk", "mohawk"
        }, {
            "mohawkblond", "mohawk"
        }, {
            "mohawkpink", "mohawk"
        }, {
            "mohawkbeard", "mohawk"
        }, {
            "afro", "afro"
        }, {
            "afrotash", "afro"
        }, {
            "afrobeard", "afro"
        }, {
            "afroblond", "afro"
        }, {
            "flattop", "flattop"
        }, {
            "elvishair", "elvishair"
        }, {
            "beard", "head"
        }, {
            "tash", "head"
        }, {
            "goatee", "head"
        }, {
            "afrogoatee", "afro"
        },
    };
    constexpr ClothDef kTrousers[] = {
        {
            "player_legs", "legs"
        }, {
            "worktrcamogrn", "worktr"
        }, {
            "worktrcamogry", "worktr"
        }, {
            "worktrgrey", "worktr"
        }, {
            "worktrkhaki", "worktr"
        }, {
            "tracktr", "tracktr"
        }, {
            "tracktreris", "tracktr"
        }, {
            "jeansdenim", "jeans"
        }, {
            "legsblack", "legs"
        }, {
            "legsheart", "legs"
        }, {
            "biegetr", "chinosb"
        }, {
            "tracktrpro", "tracktr"
        }, {
            "tracktrwhstr", "tracktr"
        }, {
            "tracktrblue", "tracktr"
        }, {
            "tracktrgang", "tracktr"
        }, {
            "bbshortwht", "boxingshort"
        }, {
            "boxshort", "boxingshort"
        }, {
            "bbshortred", "boxingshort"
        }, {
            "shellsuittr", "tracktr"
        }, {
            "shortsgrey", "shorts"
        }, {
            "shortskhaki", "shorts"
        }, {
            "chongergrey", "chonger"
        }, {
            "chongergang", "chonger"
        }, {
            "chongerred", "chonger"
        }, {
            "chongerblue", "chonger"
        }, {
            "shortsgang", "shorts"
        }, {
            "denimsgang", "jeans"
        }, {
            "denimsred", "jeans"
        }, {
            "chinosbiege", "chinosb"
        }, {
            "chinoskhaki", "chinosb"
        }, {
            "cutoffchinos", "shorts"
        }, {
            "cutoffchinosblue", "shorts"
        }, {
            "chinosblack", "chinosb"
        }, {
            "chinosblue", "chinosb"
        }, {
            "leathertr", "leathertr"
        }, {
            "leathertrchaps", "leathertr"
        }, {
            "suit1trgrey", "suit1tr"
        }, {
            "suit1trblk", "suit1tr"
        }, {
            "cutoffdenims", "shorts"
        }, {
            "suit1trred", "suit1tr"
        }, {
            "suit1trblue", "suit1tr"
        }, {
            "suit1tryellow", "suit1tr"
        }, {
            "suit1trgreen", "suit1tr"
        }, {
            "suit1trblk2", "suit1tr"
        }, {
            "suit1trgang", "suit1tr"
        },
    };
    constexpr ClothDef kShoes[] = {
        {
            "foot", "feet"
        }, {
            "cowboyboot2", "biker"
        }, {
            "bask2semi", "bask1"
        }, {
            "bask1eris", "bask1"
        }, {
            "sneakerbincgang", "sneaker"
        }, {
            "sneakerbincblu", "sneaker"
        }, {
            "sneakerbincblk", "sneaker"
        }, {
            "sandal", "flipflop"
        }, {
            "sandalsock", "flipflop"
        }, {
            "flipflop", "flipflop"
        }, {
            "hitop", "bask1"
        }, {
            "convproblk", "conv"
        }, {
            "convproblu", "conv"
        }, {
            "convprogrn", "conv"
        }, {
            "sneakerprored", "sneaker"
        }, {
            "sneakerproblu", "sneaker"
        }, {
            "sneakerprowht", "sneaker"
        }, {
            "bask1prowht", "bask1"
        }, {
            "bask1problk", "bask1"
        }, {
            "boxingshoe", "biker"
        }, {
            "convheatblk", "conv"
        }, {
            "convheatred", "conv"
        }, {
            "convheatorn", "conv"
        }, {
            "sneakerheatwht", "sneaker"
        }, {
            "sneakerheatgry", "sneaker"
        }, {
            "sneakerheatblk", "sneaker"
        }, {
            "bask2heatwht", "bask1"
        }, {
            "bask2heatband", "bask1"
        }, {
            "timbergrey", "bask1"
        }, {
            "timberred", "bask1"
        }, {
            "timberfawn", "bask1"
        }, {
            "timberhike", "bask1"
        }, {
            "cowboyboot", "biker"
        }, {
            "biker", "biker"
        }, {
            "snakeskin", "biker"
        }, {
            "shoedressblk", "shoe"
        }, {
            "shoedressbrn", "shoe"
        }, {
            "shoespatz", "shoe"
        },
    };
    ClothTable GetClothTable(int type) {
        switch (type) {
            case 0:
                return {
                    kShirts, std::size(kShirts)
            };
            case 1:
                return {
                    kHeads, std::size(kHeads)
            };
            case 2:
                return {
                    kTrousers, std::size(kTrousers)
            };
            case 3:
                return {
                    kShoes, std::size(kShoes)
            };
            default:
                return {
                    nullptr, 0
            };
        }
    }
    struct BodyType {
        const char *name;
        int id;
    };
    constexpr BodyType kBodyTypes[] = {
        {
            "shirt", 0
        }, {
            "head", 1
        }, {
            "trousers", 2
        }, {
            "shoes", 3
        }, {
            "lupperarm", 4
        }, {
            "llowerarm", 5
        }, {
            "rupperarm", 6
        }, {
            "rlowerarm", 7
        }, {
            "back", 8
        }, {
            "lchest", 9
        }, {
            "rchest", 10
        }, {
            "stomach", 11
        }, {
            "lowerback", 12
        }, {
            "necklace", 13
        }, {
            "watches", 14
        }, {
            "glasses", 15
        }, {
            "hats", 16
        }, {
            "extra", 17
        },
    };
    int ResolveBodyType(std::string_view s) {
        if (IsNumber(s)) {
            int id;
            return (ParseInt(s, id) && id >= 0 && id <= 17) ? id : -1;
        }
        const std::string n = Norm(s);
        if (n == "hair")return 1;
        for (const auto &d : kBodyTypes)if (n == d.name)return d.id;
        return -1;
    }
    struct ModDef {
        const char *name;
        int id;
    };
    constexpr ModDef kWheelMods[] = {
        {
            "offroad", 1025
        }, {
            "shadow", 1073
        }, {
            "mega", 1074
        }, {
            "rimshine", 1075
        }, {
            "wires", 1076
        }, {
            "classic", 1077
        }, {
            "twist", 1078
        }, {
            "cutter", 1079
        }, {
            "switch", 1080
        }, {
            "grove", 1081
        }, {
            "import", 1082
        }, {
            "dollar", 1083
        }, {
            "trance", 1084
        }, {
            "atomic", 1085
        }, {
            "ahab", 1096
        }, {
            "virtual", 1097
        }, {
            "access", 1098
        },
    };
    constexpr ModDef kNitroMods[] = {
        {
            "2", 1009
        }, {
            "5", 1008
        }, {
            "10", 1010
        },
    };
    struct VmodSub {
        const char *name;
        const char *desc;
    };
    constexpr VmodSub kVmodSubs[] = {
        {
            "nitro", "<2|5|10|off>   (default 10)"
        }, {
            "wheels", "<name|id>"
        }, {
            "hydraulics", "add hydraulics"
        }, {
            "stereo", "add stereo"
        }, {
            "add", "<component id 1000-1193>"
        }, {
            "remove", "<component id 1000-1193>"
        },
    };
    constexpr int kFirstVehMod = 1000, kLastVehMod = 1193;
    bool IsWheelModId(int id) {
        for (const auto &w : kWheelMods)if (w.id == id)return true;
        return false;
    }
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
