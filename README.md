# SA TERMINAL


## Commands

```cpp

constexpr Cmd kCmds[] = {
    { "changeme",  CmdChangeMe,  "<ped_id>" },
    { "skin",      CmdSkin,      "<special_name>   e.g. tenpen, sweet, ryder" },
    { "weapon",    CmdWeapon,    "<id|name> [ammo]" },
    { "wep",       CmdWeapon,    "<id|name> [ammo]", true },
    { "veh",       CmdVeh,       "<id|name> [nitro]" },
    { "tp",        CmdTp,        "<x> <y> [z]" },
    { "lock",      CmdLock,      "" },
    { "engine",    CmdEngine,    "" },
    { "light",     CmdLight,     "" },
    { "vcol",      CmdVcol,      "<primary> <secondary> [tertiary] [quaternary]   (0-126)" },
    { "gamespeed", CmdGameSpeed, "<0.0 - 1.0>" },
    { "time",      CmdTime,      "<0-23>" },
    { "weather",   CmdWeather,   "<0-22>" },
    { "door",      CmdDoor,      "<0-5 | -1 = all>" },
    { "hp",        CmdHp,        "<value>" },
    { "armor",     CmdArmor,     "<value>" },
    { "money",     CmdMoney,     "<amount | +amount | -amount>" },
    { "star",      CmdStar,      "<0-6 | -1 = aezakmi>" },
    { "pim",       CmdPim,       "<b> <f> <e> <c> <m>   (1 or 0)" },
    { "vim",       CmdVim,       "<b> <f> <e> <c> <m>   (1 or 0)" },
    { "db",        CmdDb,        "[n]" },
    { "walkstyle", CmdWalkStyle, "[group]   (no group = cycle)" },
    { "ws",        CmdWalkStyle, "[group]   (no group = cycle)", true },
    { "fightstyle",CmdFightStyle,"<4-16>" },
    { "fps",       CmdFps,       "[limit 20-240]   (no arg = toggle counter)" },
    { "brightness",CmdBrightness,"<10-200>   (100 = default)" },
    { "gamma",     CmdGamma,     "<0.4-2.5>   (1.0 = default)" },
    { "hue",       CmdHue,       "<0-360 | off> [strength 0-100]" },
    { "saturation",CmdSaturation,"<0-300>   (100 = default)" },
    { "gfxreset",  CmdGfxReset,  "" },
    { "stat",      CmdStat,      "<name|id> [value]   (no value = show it)" },
    { "body",      CmdBody,      "<type> <index|off>  or  <type> <texture> <model>" },
    { "xyz",       CmdXyz,       "" },
    { "action",    CmdAction,    "<name | stop>" },
    { "clear",     CmdClear,     "" },
    { "help",      CmdHelp,      "" },
    { "exit",      CmdExit,      "" },
};


```