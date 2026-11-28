#include "cmd.h"
using namespace cmd;
namespace cmd {
    constexpr WeaponDef kWeapons[] = {
        {
            "unarmed", 0
        }, {
            "brassknuckle", 1
        }, {
            "golfclub", 2
        }, {
            "nightstick", 3
        }, {
            "knife", 4
        }, {
            "baseballbat", 5
        }, {
            "shovel", 6
        }, {
            "poolcue", 7
        }, {
            "katana", 8
        }, {
            "chainsaw", 9
        }, {
            "dildo", 10
        }, {
            "dildo2", 11
        }, {
            "vibrator", 12
        }, {
            "vibrator2", 13
        }, {
            "flowers", 14
        }, {
            "cane", 15
        }, {
            "grenade", 16
        }, {
            "teargas", 17
        }, {
            "molotov", 18
        }, {
            "pistol", 22
        }, {
            "silenced", 23
        }, {
            "deagle", 24
        }, {
            "shotgun", 25
        }, {
            "sawnoff", 26
        }, {
            "spas12", 27
        }, {
            "uzi", 28
        }, {
            "mp5", 29
        }, {
            "ak47", 30
        }, {
            "m4", 31
        }, {
            "tec9", 32
        }, {
            "rifle", 33
        }, {
            "sniper", 34
        }, {
            "rpg", 35
        }, {
            "heatseeker", 36
        }, {
            "flamethrower", 37
        }, {
            "minigun", 38
        }, {
            "satchel", 39
        }, {
            "detonator", 40
        }, {
            "spraycan", 41
        }, {
            "extinguisher", 42
        }, {
            "camera", 43
        }, {
            "nvg", 44
        }, {
            "infrared", 45
        }, {
            "parachute", 46
        },
    };
    constexpr WeaponDef kWeaponAliases[] = {
        {
            "fist", 0
        }, {
            "brassknuckles", 1
        }, {
            "nitestick", 3
        }, {
            "bat", 5
        }, {
            "dildo1", 10
        }, {
            "vibe1", 12
        }, {
            "vibe2", 13
        }, {
            "colt45", 22
        }, {
            "silencedpistol", 23
        }, {
            "deserteagle", 24
        }, {
            "chromegun", 25
        }, {
            "sawnoffshotgun", 26
        }, {
            "combatshotgun", 27
        }, {
            "spas", 27
        }, {
            "microuzi", 28
        }, {
            "countryrifle", 33
        }, {
            "sniperrifle", 34
        }, {
            "rocketlauncher", 35
        }, {
            "heatseek", 36
        }, {
            "flame", 37
        }, {
            "nightvision", 44
        }, {
            "thermal", 45
        },
    };
    std::span < const WeaponDef > WeaponTable() {
        return kWeapons;
    }
    int ResolveWeaponName(std::string_view raw) {
        const std::string n = Norm(raw);
        if (n.empty())return -1;
        for (const auto &w : kWeapons)if (n == w.name)return w.id;
        for (const auto &w : kWeaponAliases)if (n == w.name)return w.id;
        return -1;
    }
    bool IsValidWeaponId(int id) {
        return id >= 0 && id <= kMaxWeaponId && !(id >= 19 && id <= 21);
    }
}
