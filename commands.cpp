#include "terminal.h"
#include "CPools.h"
// Script commands are used for: clothes (body), animations (action). Compile-time cost is
// confined to this one file.
#include "extensions/ScriptCommands.h"

#include <string_view>
#include <vector>
#include <algorithm>

namespace {

// ---------------------------------------------------------------- constants

constexpr int kMaxModels = 20000;
constexpr int kFirstVehicle = 400, kLastVehicle = 611;
constexpr int kMaxWeaponId = 46;
constexpr int kWeatherCount = 23;
constexpr int kMaxCarColour = 126;
constexpr float kWorldLimit = 3000.0f;

// ---------------------------------------------------------------- args

struct Args {
    std::string_view v[6];
    size_t n = 0;
    std::string_view operator[](size_t i) const { return i < n ? v[i] : std::string_view{}; }
    bool Has(size_t i) const { return i < n; }
};

Args Tokenize(std::string_view s) {
    Args a;
    size_t i = 0;
    while (i < s.size() && a.n < 6) {
        while (i < s.size() && s[i] == ' ') ++i;
        const size_t start = i;
        while (i < s.size() && s[i] != ' ') ++i;
        if (i > start) a.v[a.n++] = s.substr(start, i - start);
    }
    return a;
}

void Err(const std::string& m)   { AddToHistory(m, kColRed); }
void Ok(const std::string& m)    { AddToHistory(m, kColWhite); }
void Usage(const char* u)        { AddToHistory(std::string("usage: ") + u, kColRed); }

// ---------------------------------------------------------------- safety helpers

bool GameBusy() {
    return FrontEndMenuManager.m_bMenuActive || CTimer::m_UserPause || CTimer::m_CodePause
        || CCutsceneMgr::ms_running;
}

enum : unsigned { kAllowVehicle = 1, kAllowDead = 2 };

CPlayerPed* RequirePlayer(unsigned flags = 0) {
    if (GameBusy()) { Err("error: not available while paused/menu/cutscene"); return nullptr; }
    CPlayerPed* p = FindPlayerPed(0);
    if (!p) { Err("error: player not found"); return nullptr; }
    if (!(flags & kAllowDead) && p->m_fHealth <= 0.0f) { Err("error: player is dead"); return nullptr; }
    // NOTE: p->m_pVehicle is NOT cleared when the player gets out, so testing it made `skin`
    // etc. claim "exit the vehicle" while on foot. FindPlayerVehicle() only returns a
    // vehicle the player is actually inside.
    if (!(flags & kAllowVehicle) && FindPlayerVehicle(-1, false)) { Err("error: exit the vehicle first"); return nullptr; }
    return p;
}

CVehicle* RequireVehicle() {
    CVehicle* v = GetPlayerVehicle();
    if (!v) Err("error: not in a vehicle");
    return v;
}

bool HasModelInfo(int id) {
    return id > 0 && id < kMaxModels && CModelInfo::ms_modelInfoPtrs[id] != nullptr;
}

bool ModelLoaded(int id) {
    return id >= 0 && id < kMaxModels && CModelInfo::ms_modelInfoPtrs[id]
        && CStreaming::ms_aInfoForModel[id].m_nLoadState == LOADSTATE_LOADED;
}

// ---------------------------------------------------------------- non-blocking model jobs
//
// CStreaming::LoadAllRequestedModels() blocks the game thread until the disk read is done,
// which shows up as a frame hitch every time a skin / weapon / vehicle is requested.
// Instead we only RequestModel() (non-blocking), remember what to do, and finish the work
// from ProcessJobs() on the first frame the model is actually in memory. If the model is
// already loaded the job completes immediately in the same call.

enum class JobKind : unsigned char { None, Ped, Skin, Weapon, Vehicle, Action };

struct Job {
    JobKind kind = JobKind::None;
    int model = -1;                 // ped / special / vehicle model id
    int wait[3] = { -1, -1, -1 };   // weapon: models that must be loaded
    int nWait = 0;
    eWeaponType weapon = WEAPONTYPE_UNARMED;
    int ammo = 0;                   // weapon: ammo (0 = only re-select it) / vehicle: 1 = add nitro / action: table index
    std::string label;
    ULONGLONG deadline = 0;
};

Job gJob;

void ArmJob(Job&& j, unsigned timeoutMs) {
    j.deadline = GetTickCount64() + timeoutMs;
    gJob = std::move(j);
    gJobActive = true;
}

// Jobs that re-select a weapon after a skin change have no label and stay silent.
void AnnounceLoading() {
    if (gJobActive && !gJob.label.empty()) AddToHistory("loading " + gJob.label + "...", kColGrey);
}

bool AllLoaded(const int* ids, int n) {
    for (int i = 0; i < n; ++i) if (!ModelLoaded(ids[i])) return false;
    return true;
}

// Models a weapon needs (primary first). Requests them without blocking. They are left
// GAME_REQUIRED on purpose: the old code called SetModelIsDeletable() right after
// GiveWeapon(), which let the streamer drop the model again (weapon switch, skin change...)
// and the weapon came back invisible.
int RequestWeaponModels(eWeaponType type, int out[3]) {
    CWeaponInfo* wi = CWeaponInfo::GetWeaponInfo(type);
    if (!wi) return 0;
    int n = 0;
    auto add = [&](int id) {
        if (HasModelInfo(id) && std::find(out, out + n, id) == out + n) out[n++] = id;
    };
    add(wi->m_nModelId);
    add(wi->m_nModelId2);
    if (type == WEAPONTYPE_MINIGUN) {            // the minigun also ships a "minigun2" DFF
        int idx = -1;
        if (CModelInfo::GetModelInfo("minigun2", &idx)) add(idx);
    }
    for (int i = 0; i < n; ++i) CStreaming::RequestModel(out[i], GAME_REQUIRED);
    return n;
}

template <class T> int GetActiveWeaponSlot(const T& p) {
    if constexpr (requires { p.m_nActiveWeaponSlot; }) return (int)p.m_nActiveWeaponSlot;
    else if constexpr (requires { p.m_nCurrentWeapon; }) return (int)p.m_nCurrentWeapon;
    else return -1;
}

template <class T> void ReapplyMoveAnims(T& p) {
    if constexpr (requires { p.ReApplyMoveAnims(); }) p.ReApplyMoveAnims();
    else if constexpr (requires { p.ReapplyMoveAnims(); }) p.ReapplyMoveAnims();
    else if constexpr (requires { p.SetMoveAnim(); }) p.SetMoveAnim();
}

constexpr int kSpecialBaseId = 290;
constexpr int kSpecialSlot = 9;   // slot 9 -> model ID 299 (less likely to collide with mission slots 0..3)

void SwapPlayerModel(CPlayerPed* p, int newId) {
    const int oldId = (int)p->m_nModelIndex;
    if (oldId == newId) return;

    eWeaponType cur = WEAPONTYPE_UNARMED;
    const int slot = GetActiveWeaponSlot(*p);
    if (slot >= 0 && slot < 13) cur = p->m_aWeapons[slot].m_eWeaponType;

    p->RemoveWeaponModel(-1);
    p->SetModelIndex(newId);

    // If we switched away from our special skin slot, release it now
    if (oldId == kSpecialBaseId + kSpecialSlot && newId != oldId) {
        CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
    }

    if (newId == 0) {
        CClothes::RebuildPlayer(p, false);
    } else {
        ReapplyMoveAnims(*p);
    }

    if (cur != WEAPONTYPE_UNARMED) {
        Job j;
        j.kind = JobKind::Weapon;
        j.weapon = cur;
        j.ammo = 0;                                  // re-select only
        j.nWait = RequestWeaponModels(cur, j.wait);
        if (AllLoaded(j.wait, j.nWait)) p->SetCurrentWeapon(cur);
        else ArmJob(std::move(j), 3000);             // finishes when the model has streamed in
    }
}

// ---------------------------------------------------------------- name tables

// lower-case, strips spaces / '_' / '-'  ("Desert Eagle" -> "deserteagle")
std::string Norm(std::string_view s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) {
        if (c == ' ' || c == '_' || c == '-') continue;
        r.push_back((char)std::tolower((unsigned char)c));
    }
    return r;
}

struct WeaponDef { const char* name; int id; };

// Canonical names: shown in the popup and used by tab completion. They contain no '_'
// because the terminal can't type one.
constexpr WeaponDef kWeapons[] = {
    { "unarmed", 0 },      { "brassknuckle", 1 }, { "golfclub", 2 },   { "nightstick", 3 },
    { "knife", 4 },        { "baseballbat", 5 },  { "shovel", 6 },     { "poolcue", 7 },
    { "katana", 8 },       { "chainsaw", 9 },     { "dildo", 10 },     { "dildo2", 11 },
    { "vibrator", 12 },    { "vibrator2", 13 },   { "flowers", 14 },   { "cane", 15 },
    { "grenade", 16 },     { "teargas", 17 },     { "molotov", 18 },   { "pistol", 22 },
    { "silenced", 23 },    { "deagle", 24 },      { "shotgun", 25 },   { "sawnoff", 26 },
    { "spas12", 27 },      { "uzi", 28 },         { "mp5", 29 },       { "ak47", 30 },
    { "m4", 31 },          { "tec9", 32 },        { "rifle", 33 },     { "sniper", 34 },
    { "rpg", 35 },         { "heatseeker", 36 },  { "flamethrower", 37 }, { "minigun", 38 },
    { "satchel", 39 },     { "detonator", 40 },   { "spraycan", 41 },  { "extinguisher", 42 },
    { "camera", 43 },      { "nvg", 44 },         { "infrared", 45 },  { "parachute", 46 },
};

// Extra spellings accepted by `weapon` (already in Norm() form). Not shown in the popup.
constexpr WeaponDef kWeaponAliases[] = {
    { "fist", 0 }, { "brassknuckles", 1 }, { "nitestick", 3 }, { "bat", 5 }, { "dildo1", 10 },
    { "vibe1", 12 }, { "vibe2", 13 }, { "colt45", 22 }, { "silencedpistol", 23 },
    { "deserteagle", 24 }, { "chromegun", 25 }, { "sawnoffshotgun", 26 }, { "combatshotgun", 27 },
    { "spas", 27 }, { "microuzi", 28 }, { "countryrifle", 33 }, { "sniperrifle", 34 },
    { "rocketlauncher", 35 }, { "heatseek", 36 }, { "flame", 37 }, { "nightvision", 44 },
    { "thermal", 45 },
};

int ResolveWeaponName(std::string_view raw) {
    const std::string n = Norm(raw);
    if (n.empty()) return -1;
    for (const auto& w : kWeapons)       if (n == w.name) return w.id;
    for (const auto& w : kWeaponAliases) if (n == w.name) return w.id;
    return -1;
}

// Walk-style groups = anim association group ids (the same ids MTA uses for
// setPedWalkingStyle). All of them live in ped.ifp, which is always loaded.
// The old code looked the group up BY NAME with CAnimManager::GetFirstAssocGroup(), which
// matches anim *block* names, not group names - so "man"/"gang1"/... were never found and
// nothing was applied.
struct WalkDef { std::string_view name; unsigned id; };
constexpr WalkDef kWalkGroups[] = {
    { "player", 54 },    { "man", 118 },       { "shuffle", 119 },   { "oldman", 120 },
    { "gang1", 121 },    { "gang2", 122 },     { "oldfatman", 123 }, { "fatman", 124 },
    { "jogger", 125 },   { "drunkman", 126 },  { "blindman", 127 },  { "woman", 129 },
    { "shopping", 130 }, { "busywoman", 131 }, { "sexywoman", 132 }, { "pro", 133 },
    { "oldwoman", 134 }, { "fatwoman", 135 },  { "jogwoman", 136 },  { "oldfatwoman", 137 },
};


// ---- stats -------------------------------------------------------------------------
// ids from https://gtamods.com/wiki/List_of_statistics_(SA) ; any id 0-342 also works.
struct StatDef { const char* name; int id; };
constexpr StatDef kStats[] = {
    { "fat", 21 }, { "stamina", 22 }, { "muscle", 23 }, { "maxhealth", 24 }, { "sexappeal", 25 },
    { "respect", 68 },
    { "pistol", 69 }, { "silenced", 70 }, { "deagle", 71 }, { "shotgun", 72 }, { "sawnoff", 73 },
    { "spas12", 74 }, { "uzi", 75 }, { "mp5", 76 }, { "ak47", 77 }, { "m4", 78 }, { "rifle", 79 },
    { "appearance", 80 }, { "gambling", 81 },
    { "deaths", 120 }, { "kills", 121 }, { "busted", 133 }, { "days", 134 }, { "cheated", 137 },
    { "driving", 160 }, { "photos", 166 }, { "flying", 223 }, { "lung", 225 },
    { "bike", 229 }, { "cycling", 230 }, { "luck", 233 },
    { "horseshoes", 241 }, { "oysters", 243 }, { "calories", 245 },
    { "playtime", 320 }, { "packages", 321 }, { "tags", 322 },
};
constexpr int kMaxStatId = 342;

int ResolveStat(std::string_view s) {
    if (IsNumber(s)) { int id; return (ParseInt(s, id) && id >= 0 && id <= kMaxStatId) ? id : -1; }
    const std::string n = Norm(s);
    for (const auto& d : kStats) if (n == d.name) return d.id;
    return -1;
}

// skills / body stats live in 0..1000
bool IsSkillStat(int id) {
    return (id >= 21 && id <= 25) || (id >= 69 && id <= 81) || id == 160 || id == 223 ||
           id == 225 || id == 229 || id == 230;
}

// ---- CJ clothes (index tables from https://wiki.multitheftauto.com/wiki/CJ_Clothes) ----
struct ClothDef { const char* tex; const char* model; };
struct ClothTable { const ClothDef* items; size_t n; };

constexpr ClothDef kShirts[] = {
    {"player_torso","torso"},{"vestblack","vest"},{"vest","vest"},{"tshirt2horiz","tshirt2"},
    {"tshirtwhite","tshirt"},{"tshirtilovels","tshirt"},{"tshirtblunts","tshirt"},{"shirtbplaid","shirtb"},
    {"shirtbcheck","shirtb"},{"field","field"},{"tshirterisyell","tshirt"},{"tshirterisorn","tshirt"},
    {"trackytop2eris","trackytop1"},{"bbjackrim","bbjack"},{"bballjackrstar","bbjack"},{"baskballdrib","baskball"},
    {"baskballrim","baskball"},{"sixtyniners","tshirt"},{"bandits","baseball"},{"tshirtprored","tshirt"},
    {"tshirtproblk","tshirt"},{"trackytop1pro","trackytop1"},{"hockeytop","sweat"},{"bbjersey","sleevt"},
    {"shellsuit","trackytop1"},{"tshirtheatwht","tshirt"},{"tshirtbobomonk","tshirt"},{"tshirtbobored","tshirt"},
    {"tshirtbase5","tshirt"},{"tshirtsuburb","tshirt"},{"hoodyamerc","hoodya"},{"hoodyabase5","hoodya"},
    {"hoodyarockstar","hoodya"},{"wcoatblue","wcoat"},{"coach","coach"},{"coachsemi","coach"},
    {"sweatrstar","sweat"},{"hoodyAblue","hoodyA"},{"hoodyAblack","hoodyA"},{"hoodyAgreen","hoodyA"},
    {"sleevtbrown","sleevt"},{"shirtablue","shirta"},{"shirtayellow","shirta"},{"shirtagrey","shirta"},
    {"shirtbgang","shirtb"},{"tshirtzipcrm","tshirt"},{"tshirtzipgry","tshirt"},{"denimfade","denim"},
    {"bowling","hawaii"},{"hoodjackbeige","hoodjack"},{"baskballloc","baskball"},{"tshirtlocgrey","tshirt"},
    {"tshirtmaddgrey","tshirt"},{"tshirtmaddgrn","tshirt"},{"suit1grey","suit1"},{"suit1blk","suit1"},
    {"leather","leather"},{"painter","painter"},{"hawaiiwht","hawaii"},{"hawaiired","hawaii"},
    {"sportjack","trackytop1"},{"suit1red","suit1"},{"suit1blue","suit1"},{"suit1yellow","suit1"},
    {"suit2grn","suit2"},{"tuxedo","suit2"},{"suit1gang","suit1"},{"letter","sleevt"},
};
constexpr ClothDef kHeads[] = {
    {"player_face","head"},{"hairblond","head"},{"hairred","head"},{"hairblue","head"},{"hairgreen","head"},
    {"hairpink","head"},{"bald","head"},{"baldbeard","head"},{"baldtash","head"},{"baldgoatee","head"},
    {"highfade","head"},{"highafro","highafro"},{"wedge","wedge"},{"slope","slope"},{"jhericurl","jheri"},
    {"cornrows","cornrows"},{"cornrowsb","cornrows"},{"tramline","tramline"},{"groovecut","groovecut"},
    {"mohawk","mohawk"},{"mohawkblond","mohawk"},{"mohawkpink","mohawk"},{"mohawkbeard","mohawk"},
    {"afro","afro"},{"afrotash","afro"},{"afrobeard","afro"},{"afroblond","afro"},{"flattop","flattop"},
    {"elvishair","elvishair"},{"beard","head"},{"tash","head"},{"goatee","head"},{"afrogoatee","afro"},
};
constexpr ClothDef kTrousers[] = {
    {"player_legs","legs"},{"worktrcamogrn","worktr"},{"worktrcamogry","worktr"},{"worktrgrey","worktr"},
    {"worktrkhaki","worktr"},{"tracktr","tracktr"},{"tracktreris","tracktr"},{"jeansdenim","jeans"},
    {"legsblack","legs"},{"legsheart","legs"},{"biegetr","chinosb"},{"tracktrpro","tracktr"},
    {"tracktrwhstr","tracktr"},{"tracktrblue","tracktr"},{"tracktrgang","tracktr"},{"bbshortwht","boxingshort"},
    {"boxshort","boxingshort"},{"bbshortred","boxingshort"},{"shellsuittr","tracktr"},{"shortsgrey","shorts"},
    {"shortskhaki","shorts"},{"chongergrey","chonger"},{"chongergang","chonger"},{"chongerred","chonger"},
    {"chongerblue","chonger"},{"shortsgang","shorts"},{"denimsgang","jeans"},{"denimsred","jeans"},
    {"chinosbiege","chinosb"},{"chinoskhaki","chinosb"},{"cutoffchinos","shorts"},{"cutoffchinosblue","shorts"},
    {"chinosblack","chinosb"},{"chinosblue","chinosb"},{"leathertr","leathertr"},{"leathertrchaps","leathertr"},
    {"suit1trgrey","suit1tr"},{"suit1trblk","suit1tr"},{"cutoffdenims","shorts"},{"suit1trred","suit1tr"},
    {"suit1trblue","suit1tr"},{"suit1tryellow","suit1tr"},{"suit1trgreen","suit1tr"},{"suit1trblk2","suit1tr"},
    {"suit1trgang","suit1tr"},
};
constexpr ClothDef kShoes[] = {
    {"foot","feet"},{"cowboyboot2","biker"},{"bask2semi","bask1"},{"bask1eris","bask1"},
    {"sneakerbincgang","sneaker"},{"sneakerbincblu","sneaker"},{"sneakerbincblk","sneaker"},{"sandal","flipflop"},
    {"sandalsock","flipflop"},{"flipflop","flipflop"},{"hitop","bask1"},{"convproblk","conv"},
    {"convproblu","conv"},{"convprogrn","conv"},{"sneakerprored","sneaker"},{"sneakerproblu","sneaker"},
    {"sneakerprowht","sneaker"},{"bask1prowht","bask1"},{"bask1problk","bask1"},{"boxingshoe","biker"},
    {"convheatblk","conv"},{"convheatred","conv"},{"convheatorn","conv"},{"sneakerheatwht","sneaker"},
    {"sneakerheatgry","sneaker"},{"sneakerheatblk","sneaker"},{"bask2heatwht","bask1"},{"bask2heatband","bask1"},
    {"timbergrey","bask1"},{"timberred","bask1"},{"timberfawn","bask1"},{"timberhike","bask1"},
    {"cowboyboot","biker"},{"biker","biker"},{"snakeskin","biker"},{"shoedressblk","shoe"},
    {"shoedressbrn","shoe"},{"shoespatz","shoe"},
};

ClothTable GetClothTable(int type) {
    switch (type) {
        case 0: return { kShirts, std::size(kShirts) };
        case 1: return { kHeads, std::size(kHeads) };
        case 2: return { kTrousers, std::size(kTrousers) };
        case 3: return { kShoes, std::size(kShoes) };
        default: return { nullptr, 0 };
    }
}

struct BodyType { const char* name; int id; };
constexpr BodyType kBodyTypes[] = {
    { "shirt", 0 }, { "head", 1 }, { "trousers", 2 }, { "shoes", 3 },
    { "lupperarm", 4 }, { "llowerarm", 5 }, { "rupperarm", 6 }, { "rlowerarm", 7 },
    { "back", 8 }, { "lchest", 9 }, { "rchest", 10 }, { "stomach", 11 }, { "lowerback", 12 },
    { "necklace", 13 }, { "watches", 14 }, { "glasses", 15 }, { "hats", 16 }, { "extra", 17 },
};

int ResolveBodyType(std::string_view s) {
    if (IsNumber(s)) { int id; return (ParseInt(s, id) && id >= 0 && id <= 17) ? id : -1; }
    const std::string n = Norm(s);
    if (n == "hair") return 1;
    for (const auto& d : kBodyTypes) if (n == d.name) return d.id;
    return -1;
}

// ---- animations (ped.ifp and a few other blocks) -----------------------------------
struct ActionDef { const char* name; const char* block; const char* anim; bool loop; bool freeze; const char* desc; };
constexpr ActionDef kActions[] = {
    { "sit",       "PED",       "SEAT_idle",       true,  false, "sit on a chair" },
    { "sitground", "BEACH",     "ParkSit_M_loop",  true,  false, "sit on the ground" },
    { "sleep",     "INT_HOUSE", "BED_Loop_L",      true,  false, "lie in bed" },
    { "beach",     "BEACH",     "Lay_Bac_Loop",    true,  false, "sunbathe on your back" },
    { "wave",      "ON_LOOKERS","wave_loop",       true,  false, "wave" },
    { "taichi",    "PARK",      "Tai_Chi_Loop",    true,  false, "tai chi" },
    { "handsup",   "PED",       "handsup",         false, true,  "hands up" },
    { "cower",     "PED",       "cower",           false, true,  "cower in fear" },
    { "chat",      "PED",       "IDLE_chat",       true,  false, "talk" },
    { "tired",     "PED",       "IDLE_tired",      true,  false, "tired idle" },
    { "phone",     "PED",       "phone_talk",      true,  false, "talk on the phone" },
    { "smoke",     "SMOKING",   "M_smklean_loop",  true,  false, "lean and smoke" },
    { "lean",      "GANGS",     "leanIDLE",        true,  false, "lean on a wall" },
    { "dance",     "DANCING",   "dnce_M_a",        true,  false, "dance" },
    { "stretch",   "PLAYIDLES", "stretch",         false, false, "stretch" },
    { "shoulder",  "PLAYIDLES", "shldr",           false, false, "shoulder roll" },
    { "riot",      "RIOT",      "RIOT_ANGRY",      true,  false, "angry crowd" },
    { "chant",     "RIOT",      "RIOT_chant",      true,  false, "chant" },
};

// CAnimManager::GetAnimation() with an unknown name returns null and the game would crash
// later in the task, so check first. Template: stays compile-safe on older SDK headers.
template <class M> bool AnimExists(const char* block, const char* name) {
    if constexpr (requires { M::GetAnimation(name, M::GetAnimationBlock(block)); }) {
        auto* b = M::GetAnimationBlock(block);
        return b && M::GetAnimation(name, b) != nullptr;
    } else {
        return true;
    }
}

void StartAction(CPlayerPed* p, const ActionDef& a) {
    if (!AnimExists<CAnimManager>(a.block, a.anim)) {
        Err(std::string("error: animation '") + a.anim + "' not found in block " + a.block);
        return;
    }
    Command<Commands::TASK_PLAY_ANIM>(CPools::GetPedRef(p), a.anim, a.block, 4.0f,
                                      (int)a.loop, 0, 0, (int)a.freeze, -1);
    gActionActive = true;
    Ok(std::string("action -> ") + a.name + "   (move, or 'action stop', to end)");
}


// ---- walk style: keep our group alive ------------------------------------------------
// CPlayerPed::ProcessAnimGroups() (0x6098F0) runs EVERY frame and forces m_nAnimGroup back to
// the group it derives from the player state (fat/muscle, weapon, jetpack...). That is why a
// one-off "set group + ReApplyMoveAnims" was undone on the very next frame. We redirect the
// call(s) to it: while a walk style is forced we keep our group, otherwise the original runs.
unsigned gForcedWalk = 0;     // 0 = off
bool gWalkHooked = false;

void __fastcall HookProcessAnimGroups(CPlayerPed* self, void*) {
    if (gForcedWalk && self == FindPlayerPed(0)) {
        if (self->m_nAnimGroup != gForcedWalk) {          // e.g. after a skin change
            self->m_nAnimGroup = gForcedWalk;
            self->ReApplyMoveAnims();
        }
        return;
    }
    self->ProcessAnimGroups();                            // original (plugin-sdk calls 0x6098F0)
}

// ---------------------------------------------------------------- commands

void CmdChangeMe(const Args& a) {
    int id;
    if (!ParseInt(a[1], id)) { Usage("changeme <ped_id>"); return; }
    if (id < 0 || id >= kMaxModels) { Err("error: id out of bounds"); return; }
    CBaseModelInfo* mi = CModelInfo::ms_modelInfoPtrs[id];
    if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_PED) { Err("error: not a ped model"); return; }

    CPlayerPed* p = RequirePlayer();
    if (!p) return;

    if (id == 0) { SwapPlayerModel(p, 0); Ok("model -> 0"); return; }

    CStreaming::RequestModel(id, GAME_REQUIRED);      // non-blocking
    Job j;
    j.kind = JobKind::Ped;
    j.model = id;
    j.label = "model " + std::to_string(id);
    ArmJob(std::move(j), 5000);
    ProcessJobs();                                     // finishes now if already loaded
    AnnounceLoading();
}
void CmdSkin(const Args& a) {
    if (!a.Has(1)) { Usage("skin <special_name>"); return; }

    // SA special actor names are max 7 chars (8-byte buffer) and lowercase in IMG
    if (a[1].size() > 7) {
        Err("error: special actor name must be <= 7 chars (e.g. tenpen, sweet, ryder)");
        return;
    }
    const std::string name = ToLower(a[1]);

    CPlayerPed* p = RequirePlayer();
    if (!p) return;

    const int modelId = kSpecialBaseId + kSpecialSlot;

    // If already using this special slot, switch to CJ temporarily so the slot can reload cleanly
    if (p->m_nModelIndex == modelId) {
        SwapPlayerModel(p, 0);
    }
    CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);

    // 1. Request into kSpecialSlot (maps to modelId = 290 + kSpecialSlot)
    CStreaming::RequestSpecialChar(kSpecialSlot, name.c_str(), GAME_REQUIRED);
    CStreaming::LoadAllRequestedModels(false);

    // 2. Verify both special char flag and model load state
    if (!CStreaming::HasSpecialCharLoaded(kSpecialSlot) || !ModelLoaded(modelId)) {
        CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
        Err("error: special actor '" + name + "' not found");
        return;
    }

    // 3. Swap player to matching modelId (290 + kSpecialSlot) — do NOT mark deletable yet
    SwapPlayerModel(p, modelId);

    AddToHistory("skin applied -> " + name, kColGreen);
}
bool IsValidWeaponId(int id) { return id >= 0 && id <= kMaxWeaponId && !(id >= 19 && id <= 21); }

void CmdWeapon(const Args& a) {
    if (!a.Has(1)) { Usage("weapon <id|name> [ammo]"); return; }

    int id = -1;
    if (IsNumber(a[1])) {
        if (!ParseInt(a[1], id)) id = -1;
    } else {
        // Reconstruct name for weapons with spaces (e.g. "desert eagle")
        std::string nameStr(a[1]);
        for (size_t i = 2; i < a.n; ++i) {
            if (IsNumber(a[i])) break;            // stop at ammo argument
            nameStr += ' ';
            nameStr += a[i];
        }
        id = ResolveWeaponName(nameStr);
        if (id < 0) id = GetWeaponIdByName(nameStr);   // fall back to the game's own names
    }
    if (!IsValidWeaponId(id)) { Err("error: unknown weapon (press Tab after 'weapon ' to list)"); return; }

    int ammo = 500;
    for (size_t i = 2; i < a.n; ++i) {
        if (IsNumber(a[i])) {
            if (!ParseInt(a[i], ammo)) ammo = 500;
            break;
        }
    }
    ammo = std::clamp(ammo, 1, 99999);

    CPlayerPed* p = RequirePlayer(kAllowVehicle);
    if (!p) return;

    Job j;
    j.kind = JobKind::Weapon;
    j.weapon = (eWeaponType)id;
    j.ammo = ammo;
    j.nWait = RequestWeaponModels(j.weapon, j.wait);   // non-blocking
    j.label = "weapon " + std::to_string(id);
    ArmJob(std::move(j), 5000);
    ProcessJobs();                                     // finishes now if already loaded
    AnnounceLoading();
}

void CmdFightStyle(const Args& a) {
    int style;
    if (!ParseInt(a[1], style) || style < 4 || style > 16) {
        Usage("fightstyle <4-16>");
        Err("valid styles: 4-16");
        return;
    }
    CPlayerPed* p = RequirePlayer(kAllowVehicle);
    if (!p) return;
    p->m_nFightingStyle = (unsigned char)style;
    Ok("fight style -> " + std::to_string(style));
}

bool IsTrainModel(int id) { return id == 537 || id == 538 || id == 569 || id == 570 || id == 590; }

void CmdVeh(const Args& a) {
    if (!a.Has(1)) { Usage("veh <id|name> [nitro]"); return; }
    int id = -1;
    if (IsNumber(a[1])) { if (!ParseInt(a[1], id)) id = -1; }
    else id = GetVehicleIdByName(a[1]);

    if (id < kFirstVehicle || id > kLastVehicle) { Err("error: invalid vehicle id"); return; }
    if (IsTrainModel(id)) { Err("error: trains can't be spawned"); return; }
    if (!RequirePlayer(kAllowVehicle)) return;

    bool wantNitro = false;
    for (size_t i = 2; i <= 4; ++i) {
        if (a.Has(i) && ToLower(a[i]) == "nitro") { wantNitro = true; break; }
    }

    CStreaming::RequestModel(id, GAME_REQUIRED);       // non-blocking
    Job j;
    j.kind = JobKind::Vehicle;
    j.model = id;
    j.ammo = wantNitro ? 1 : 0;
    j.label = "vehicle " + std::to_string(id);
    ArmJob(std::move(j), 8000);
    ProcessJobs();                                     // spawns now if already loaded
    AnnounceLoading();
}

void CmdTp(const Args& a) {
    float x, y, z;
    if (!ParseFloat(a[1], x) || !ParseFloat(a[2], y)) { Usage("tp <x> <y> [z]"); return; }
    if (std::fabs(x) > kWorldLimit || std::fabs(y) > kWorldLimit) { Err("error: coords outside the map"); return; }
    if (a.Has(3)) {
        if (!ParseFloat(a[3], z) || z < -100.0f || z > 1000.0f) { Err("error: invalid z"); return; }
    } else {
        z = CWorld::FindGroundZForCoord(x, y) + 1.0f;
    }
    CPlayerPed* p = RequirePlayer(kAllowVehicle);
    if (!p) return;

    CWorld::ClearExcitingStuffFromArea(CVector(x, y, z), 10.0f, false);
    p->Teleport(CVector(x, y, z), false);
    if (CVehicle* v = GetPlayerVehicle()) v->Teleport(CVector(x, y, z), false);

    char buf[64];
    std::snprintf(buf, sizeof(buf), "teleported -> %.1f, %.1f, %.1f", x, y, z);
    Ok(buf);
}

void CmdLock(const Args&)   { if (CVehicle* v = RequireVehicle()) { v->bIsLocked = !v->bIsLocked;  Ok(std::string("vehicle locked: ") + (v->bIsLocked ? "ON" : "OFF")); } }
void CmdEngine(const Args&) { if (CVehicle* v = RequireVehicle()) { v->bEngineOn = !v->bEngineOn;  Ok(std::string("engine: ") + (v->bEngineOn ? "ON" : "OFF")); } }
void CmdLight(const Args&)  { if (CVehicle* v = RequireVehicle()) { v->bLightsOn = !v->bLightsOn;  Ok(std::string("lights: ") + (v->bLightsOn ? "ON" : "OFF")); } }

// vcol <primary> <secondary> [tertiary] [quaternary]   (first two required)
void CmdVcol(const Args& a) {
    int c[4] = { 0, 0, 0, 0 };
    int n = 0;
    for (size_t i = 1; i <= 4 && a.Has(i); ++i) {
        if (!ParseInt(a[i], c[n])) { Err("error: colour '" + std::string(a[i]) + "' is not a number"); return; }
        ++n;
    }
    if (n < 2) { Usage("vcol <primary> <secondary> [tertiary] [quaternary]   (0-126)"); return; }
    for (int i = 0; i < n; ++i)
        if (c[i] < 0 || c[i] > kMaxCarColour) { Err("error: colour ids must be 0-126"); return; }

    CVehicle* v = RequireVehicle();
    if (!v) return;
    v->m_nPrimaryColor   = (unsigned char)c[0];
    v->m_nSecondaryColor = (unsigned char)c[1];
    std::string msg = "colors -> " + std::to_string(c[0]) + ", " + std::to_string(c[1]);
    if (n >= 3) { v->m_nTertiaryColor   = (unsigned char)c[2]; msg += ", " + std::to_string(c[2]); }
    if (n >= 4) { v->m_nQuaternaryColor = (unsigned char)c[3]; msg += ", " + std::to_string(c[3]); }
    Ok(msg);
}

void CmdGameSpeed(const Args& a) {
    float s;
    if (!ParseFloat(a[1], s)) { Usage("gamespeed <0.0 - 1.0>"); return; }
    s = std::clamp(s, 0.0f, 1.0f);
    CTimer::ms_fTimeScale = s;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "game speed -> %.2f", s);
    Ok(buf);
}

void CmdTime(const Args& a) {
    int h;
    if (!ParseInt(a[1], h)) { Usage("time <0-23>"); return; }
    h = std::clamp(h, 0, 23);
    CClock::SetGameClock((unsigned char)h, 0, CClock::ms_nGameClockDays);
    Ok("time -> " + std::to_string(h) + ":00");
}

void CmdWeather(const Args& a) {
    int id;
    if (!ParseInt(a[1], id)) { Usage("weather <0-22>"); return; }
    if (id < 0 || id >= kWeatherCount) { Err("error: weather id must be 0-22"); return; }
    CWeather::ForceWeatherNow((short)id);
    Ok("weather -> " + std::to_string(id));
}

constexpr int kDoorNode[6] = { 9, 18, 16, 12, 17, 13 };

bool DoorAvailable(CVehicle* v, int door) {
    return v->IsComponentPresent(kDoorNode[door]) && !v->IsDoorMissing((eDoors)door);
}

void CmdDoor(const Args& a) {
    int d;
    if (!ParseInt(a[1], d) || d < -1 || d > 5) { Usage("door <0-5 or -1 for all>"); return; }
    CVehicle* v = RequireVehicle();
    if (!v) return;
    CPlayerPed* p = FindPlayerPed(0);

    if (d == -1) {
        static bool allOpen = false;
        allOpen = !allOpen;
        for (int i = 0; i <= 5; ++i) {
            if (DoorAvailable(v, i)) {
                v->OpenDoor(p, kDoorNode[i], (eDoors)i, allOpen ? 1.0f : 0.0f, true);
            }
        }
        Ok(allOpen ? "opened all doors" : "closed all doors");
    } else {
        if (!DoorAvailable(v, d)) { Err("error: this vehicle has no such door"); return; }
        bool isClosed = v->IsDoorClosed((eDoors)d);
        v->OpenDoor(p, kDoorNode[d], (eDoors)d, isClosed ? 1.0f : 0.0f, true);
        Ok(isClosed ? "opened door " + std::to_string(d) : "closed door " + std::to_string(d));
    }
}

void CmdHp(const Args& a) {
    int val;
    if (!ParseInt(a[1], val)) { Usage("hp <value>"); return; }
    if (CPlayerPed* p = RequirePlayer(kAllowVehicle | kAllowDead)) {
        p->m_fHealth = (float)std::max(val, 0);
        Ok("hp -> " + std::to_string(std::max(val, 0)));
    }
}

void CmdArmor(const Args& a) {
    int val;
    if (!ParseInt(a[1], val)) { Usage("armor <value>"); return; }
    if (CPlayerPed* p = RequirePlayer(kAllowVehicle | kAllowDead)) {
        p->m_fArmour = (float)std::max(val, 0);
        Ok("armor -> " + std::to_string(std::max(val, 0)));
    }
}

void CmdMoney(const Args& a) {
    std::string_view s = a[1];
    if (s.empty()) { Usage("money <amount | +amount | -amount>"); return; }
    int mode = 0;
    if (s[0] == '+') { mode = 1; s.remove_prefix(1); }
    else if (s[0] == '-') { mode = -1; s.remove_prefix(1); }

    int amount;
    if (!ParseInt(s, amount) || amount < 0) { Err("error: invalid amount"); return; }

    CPlayerInfo& info = CWorld::Players[CWorld::PlayerInFocus];
    int64_t v = (mode == 1)  ? (int64_t)info.m_nMoney + amount
              : (mode == -1) ? (int64_t)info.m_nMoney - amount
                             : amount;
    v = std::clamp<int64_t>(v, 0, INT32_MAX);
    info.m_nMoney = (int)v;
    Ok("money -> " + std::to_string((int)v));
}

void CmdStar(const Args& a) {
    int level;
    if (!ParseInt(a[1], level)) { Usage("star <0-6> (or -1 for Aezakmi)"); return; }
    CWanted* wanted = FindPlayerWanted();
    if (!wanted) { Err("error: player not found"); return; }
    if (level == -1) { wanted->CheatWantedLevel(0); Ok("Aezakmi activated"); return; }
    level = std::clamp(level, 0, 6);
    wanted->SetWantedLevel(level);
    Ok("wanted level -> " + std::to_string(level));
}

bool ParseFlags5(const Args& a, bool out[5]) {
    for (int i = 0; i < 5; ++i) { int v; if (!ParseInt(a[i + 1], v)) return false; out[i] = v != 0; }
    return true;
}

void CmdPim(const Args& a) {
    bool f[5];
    if (!ParseFlags5(a, f)) { Usage("pim <b> <f> <e> <c> <m> (1 or 0)"); return; }
    if (CPlayerPed* p = RequirePlayer(kAllowVehicle)) {
        p->bBulletProof = f[0]; p->bFireProof = f[1]; p->bExplosionProof = f[2];
        p->bCollisionProof = f[3]; p->bMeleeProof = f[4];
        Ok("player proofs set");
    }
}

void CmdVim(const Args& a) {
    bool f[5];
    if (!ParseFlags5(a, f)) { Usage("vim <b> <f> <e> <c> <m> (1 or 0)"); return; }
    if (CVehicle* v = RequireVehicle()) {
        v->bBulletProof = f[0]; v->bFireProof = f[1]; v->bExplosionProof = f[2];
        v->bCollisionProof = f[3]; v->bMeleeProof = f[4];
        Ok("vehicle proofs set");
    }
}
void CmdDb(const Args& a) {
    CPlayerPed* p = RequirePlayer(kAllowVehicle);
    if (!p) return;
    CPlayerInfo& info = CWorld::Players[CWorld::PlayerInFocus];
    CCheat::DrivebyCheat();
    /*if (!a.Has(1)) {
        info.m_bCanDoDriveBy = !info.m_bCanDoDriveBy;
        Ok(std::string("drive-by: ") + (info.m_bCanDoDriveBy ? "ON" : "OFF"));
    } else if (a[1] == "n") {
        for (int i = 0; i < 13; ++i) {
            const eWeaponType t = p->m_aWeapons[i].m_eWeaponType;
            if (t >= 22 && t <= 32) {
                p->SetCurrentWeapon(t);
                Ok("db weapon -> " + std::to_string((int)t));
                return;
            }
        }
        Err("error: no drive-by weapon found");
    } else {
        Usage("db [n]");
    }*/
}

// *** WALKSTYLE FIX ***  (see HookProcessAnimGroups above for the real cause)
void CmdWalkStyle(const Args& a) {
    static size_t idx = 0;

    CPlayerPed* p = RequirePlayer();
    if (!p) return;
    if (!p->m_pRwClump) { Err("error: player not ready"); return; }

    const WalkDef* def = nullptr;
    bool reset = false;
    if (a.Has(1)) {
        const std::string g = ToLower(a[1]);
        if (g == "off" || g == "reset") reset = true;
        else for (const WalkDef& w : kWalkGroups) if (w.name == g) { def = &w; break; }
        if (!reset && !def) { Err("error: unknown walkstyle '" + g + "' (press Tab after 'ws ' to list)"); return; }
    } else {
        idx = (idx + 1) % std::size(kWalkGroups);
        def = &kWalkGroups[idx];
    }

    if (reset || def->id == 54) {                  // back to the game's own choice
        gForcedWalk = 0;
        p->m_nAnimGroup = 54;
        ReapplyMoveAnims(*p);
        Ok("walkstyle -> default");
        return;
    }

    gForcedWalk = def->id;
    p->m_nAnimGroup = def->id;
    ReapplyMoveAnims(*p);
    Ok("walkstyle -> " + std::string(def->name) + (gWalkHooked ? " (move to see it)"
        : "   [!] hook not installed: the game may switch it back (weapon change / standing)"));
}

// ---- stat ---------------------------------------------------------------------------
void CmdStat(const Args& a) {
    if (!a.Has(1)) { Usage("stat <name|id> [value]   (no value = show it)"); return; }
    const int id = ResolveStat(a[1]);
    if (id < 0) { Err("error: unknown stat (Tab lists names, ids are 0-342)"); return; }

    if (!a.Has(2)) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "stat %d = %.1f", id, (double)CStats::GetStatValue((unsigned short)id));
        Ok(buf);
        return;
    }

    float v;
    if (!ParseFloat(a[2], v) || v < 0.0f) { Err("error: value must be a number >= 0"); return; }
    v = std::min(v, IsSkillStat(id) ? 1000.0f : 99999999.0f);

    CStats::SetStatValue((unsigned short)id, v);

    if (CPlayerPed* p = FindPlayerPed(0)) {
        if (id == 24) p->m_fMaxHealth = v / 5.69f;                       // max health stat -> hp
        if ((id == 21 || id == 23 || id == 25) && p->m_nModelIndex == 0)  // body shape follows fat/muscle
            CClothes::RebuildPlayer(p, false);
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "stat %d -> %.1f", id, (double)v);
    Ok(buf);
}

// ---- body (CJ clothes, same type/index scheme as the MTA wiki) ----------------------
void CmdBody(const Args& a) {
    if (!a.Has(2)) {
        Usage("body <type> <index|off>   or   body <type> <texture> <model>");
        return;
    }
    const int type = ResolveBodyType(a[1]);
    if (type < 0) { Err("error: unknown body type (Tab lists them, or use 0-17)"); return; }

    CPlayerPed* p = RequirePlayer();
    if (!p) return;
    if (p->m_nModelIndex != 0) { Err("error: clothes only work on the CJ model (changeme 0)"); return; }

    const ClothTable t = GetClothTable(type);
    std::string tex, model;
    const std::string arg = ToLower(a[2]);

    if (arg == "off" || arg == "remove") {
        if (t.n) { tex = t.items[0].tex; model = t.items[0].model; }     // default skin / hair / legs / feet
        // else: empty -> hash 0 = take the item off
    } else if (a.Has(3)) {
        for (std::string_view part : { a[2], a[3] })
            for (char c : part)
                if (!std::isalnum((unsigned char)c) && c != '_') { Err("error: invalid character in texture/model name"); return; }
        tex = std::string(a[2]);
        model = std::string(a[3]);
    } else if (IsNumber(a[2])) {
        int idx;
        if (!t.n) { Err("error: no index list for this type yet - use: body <type> <texture> <model>"); return; }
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

    const int th = tex.empty()   ? 0 : (int)CKeyGen::GetUppercaseKey(tex.c_str());
    const int mh = model.empty() ? 0 : (int)CKeyGen::GetUppercaseKey(model.c_str());
    Command<Commands::GIVE_PLAYER_CLOTHES>(CWorld::PlayerInFocus, th, mh, type);
    Command<Commands::BUILD_PLAYER_MODEL>(CWorld::PlayerInFocus);        // rebuilds the skin (brief pause)

    Ok("body " + std::to_string(type) + " -> " + (tex.empty() ? std::string("removed") : tex + " / " + model));
}

// ---- xyz ----------------------------------------------------------------------------
void CmdXyz(const Args&) {
    CPlayerPed* p = RequirePlayer(kAllowVehicle | kAllowDead);
    if (!p) return;

    CVehicle* veh = GetPlayerVehicle();
    CVector pos = veh ? veh->GetPosition() : p->GetPosition();

    // heading in degrees, 0 = north, counter-clockwise (same as the script GET_CHAR_HEADING)
    float rad = p->m_fHeadingCurrent;
    if (veh && veh->m_matrix) rad = std::atan2(-veh->m_matrix->up.x, veh->m_matrix->up.y);
    float deg = rad * 57.29577951f;
    deg = std::fmod(deg, 360.0f);
    if (deg < 0.0f) deg += 360.0f;

    char line[160];
    std::snprintf(line, sizeof(line), "x=%.3f  y=%.3f  z=%.3f  angle=%.1f", (double)pos.x, (double)pos.y, (double)pos.z, (double)deg);
    Ok(line);

    // append to saterm.log (game folder)
    if (FILE* f = std::fopen("saterm.log", "a")) {
        const std::time_t now = std::time(nullptr);
        char stamp[32] = "";
        if (const std::tm* tm = std::localtime(&now)) std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", tm);
        std::fprintf(f, "[%s] %s%s\n", stamp, line, veh ? "  (in vehicle)" : "");
        std::fclose(f);
    } else {
        Err("warning: could not write saterm.log");
    }
}

// ---- action -------------------------------------------------------------------------
void CmdAction(const Args& a) {
    if (!a.Has(1)) { Usage("action <name | stop>   (Tab lists them)"); return; }
    const std::string n = ToLower(a[1]);

    CPlayerPed* p = RequirePlayer();
    if (!p) return;

    if (n == "stop") {
        Command<Commands::CLEAR_CHAR_TASKS>(CPools::GetPedRef(p));
        gActionActive = false;
        Ok("action stopped");
        return;
    }

    int idx = -1;
    for (size_t i = 0; i < std::size(kActions); ++i) if (n == kActions[i].name) { idx = (int)i; break; }
    if (idx < 0) { Err("error: unknown action '" + n + "' (press Tab after 'action ' to list)"); return; }

    Command<Commands::REQUEST_ANIMATION>(kActions[idx].block);     // non-blocking
    Job j;
    j.kind = JobKind::Action;
    j.ammo = idx;
    j.label = "animation " + n;
    ArmJob(std::move(j), 6000);
    ProcessJobs();                                                  // plays now if the block is loaded
    AnnounceLoading();
}

// ---- screen / performance commands -------------------------------------------------

template <class G> bool SetFrameLimit(G& g, int v) {
    if constexpr (requires { g.frameLimit = (unsigned)v; }) { g.frameLimit = (unsigned)v; return true; }
    else return false;
}

void CmdFps(const Args& a) {
    if (!a.Has(1)) {
        gShowFps = !gShowFps;
        Ok(std::string("fps counter: ") + (gShowFps ? "ON" : "OFF"));
        return;
    }
    int v;
    if (!ParseInt(a[1], v)) { Usage("fps [limit 20-240]   (no argument = toggle counter)"); return; }
    if (v < 20 || v > 240) { Err("error: limit must be 20-240"); return; }
    if (!SetFrameLimit(RsGlobal, v)) { Err("error: frame limit not available in this SDK build"); return; }
    Ok("frame limit -> " + std::to_string(v) + " (needs the Frame Limiter option ON; SA physics expects ~25-30)");
}

void ReportGfx(bool ok, const std::string& okMsg) {
    if (ok) Ok(okMsg);
    else    Err("error: display rejected the colour ramp (exclusive fullscreen works best)");
}

void CmdBrightness(const Args& a) {
    float v;
    if (!ParseFloat(a[1], v)) { Usage("brightness <10-200>   (100 = default)"); return; }
    if (v < 10.0f || v > 200.0f) { Err("error: brightness must be 10-200"); return; }
    ReportGfx(GfxSetBrightness(v / 100.0f), "brightness -> " + std::to_string((int)v) + "%");
}

void CmdGamma(const Args& a) {
    float v;
    if (!ParseFloat(a[1], v)) { Usage("gamma <0.4-2.5>   (1.0 = default)"); return; }
    if (v < 0.4f || v > 2.5f) { Err("error: gamma must be 0.4-2.5"); return; }
    char buf[48];
    std::snprintf(buf, sizeof(buf), "gamma -> %.2f", v);
    ReportGfx(GfxSetGamma(v), buf);
}

void CmdHue(const Args& a) {
    if (a.Has(1) && ToLower(a[1]) == "off") { ReportGfx(GfxSetHue(0.0f, 0.0f), "hue tint off"); return; }
    float deg;
    if (!ParseFloat(a[1], deg)) { Usage("hue <0-360 | off> [strength 0-100]"); return; }
    if (deg < 0.0f || deg > 360.0f) { Err("error: hue must be 0-360"); return; }
    float strength = 40.0f;
    if (a.Has(2) && (!ParseFloat(a[2], strength) || strength < 0.0f || strength > 100.0f)) {
        Err("error: strength must be 0-100");
        return;
    }
    ReportGfx(GfxSetHue(deg, strength / 100.0f),
              "hue -> " + std::to_string((int)deg) + " deg, strength " + std::to_string((int)strength) + "%");
}

void CmdSaturation(const Args& a) {
    float v;
    if (!ParseFloat(a[1], v)) { Usage("saturation <0-300>   (100 = default, 0 = black & white)"); return; }
    if (v < 0.0f || v > 300.0f) { Err("error: saturation must be 0-300"); return; }
    SetSaturation(v / 100.0f);
    Ok("saturation -> " + std::to_string((int)v) + "%" + (v == 100.0f ? "" : "  (small post-process pass while active)"));
}

void CmdGfxReset(const Args&) {
    GfxReset();
    SetSaturation(1.0f);
    Ok("brightness / gamma / hue / saturation reset");
}

void CmdExit(const Args&) {
    GfxShutdown();                      // give the display its original gamma back
    Ok("Exiting game...");
    RsGlobal.quit = true;
}

void CmdClear(const Args&) { gHistory.clear(); }

void CmdHelp(const Args&) {
    AddToHistory("--- COMMANDS (type a command + space for options, Tab completes) ---", kColGreen);
    AddToHistory("changeme / skin / weapon / veh / tp", kColGreen);
    AddToHistory("weather / door / hp / armor / money", kColGreen);
    AddToHistory("lock / engine / light / vcol", kColGreen);
    AddToHistory("gamespeed / time / star / fightstyle", kColGreen);
    AddToHistory("pim / vim / db / walkstyle (ws)", kColGreen);
    AddToHistory("fps / brightness / gamma / hue / saturation / gfxreset", kColGreen);
    AddToHistory("stat / body / xyz / action", kColGreen);
    AddToHistory("clear / exit", kColGreen);
}

// ---------------------------------------------------------------- dispatch table

using Handler = void (*)(const Args&);
struct Cmd {
    std::string_view name;
    Handler fn;
    const char* usage;      // shown in the popup
    bool alias = false;     // alias: still executes, but hidden from popup / completion
};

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

} // namespace

// ---------------------------------------------------------------- suggestions + tab completion

namespace {

// Tab-cycling state. While `lastOut == input` the user is cycling through matches that
// were computed from `base` (the text before the first Tab).
struct TabState {
    std::string lastOut;
    std::string base;
    int cycle = -1;
} gTab;

std::string GetLongestCommonPrefix(const std::vector<std::string>& strs) {
    if (strs.empty()) return "";
    std::string prefix = strs[0];
    for (size_t i = 1; i < strs.size(); ++i) {
        while (strs[i].find(prefix) != 0) {
            prefix.pop_back();
            if (prefix.empty()) return "";
        }
    }
    return prefix;
}

bool RestHasNumber(const std::string& rest) {
    const Args t = Tokenize(rest);
    for (size_t i = 0; i < t.n; ++i) if (IsNumber(t[i])) return true;
    return false;
}

// Fills r.items / r.regionStart / r.completable for the given input.
// r.items[i].text is what replaces input[regionStart..] when completing.
void BuildSuggestions(const std::string& src, SuggestResult& r) {
    r = SuggestResult{};
    if (src.empty()) return;

    const size_t sp = src.find(' ');

    // 1) still typing the command name
    if (sp == std::string::npos) {
        const std::string pre = ToLower(src);
        for (const Cmd& c : kCmds)
            if (!c.alias && c.name.starts_with(pre))
                r.items.push_back({ std::string(c.name), c.usage });
        r.regionStart = 0;
        r.completable = true;
        return;
    }

    // 2) command is complete, suggest its arguments / sub commands
    const std::string cmdName = ToLower(src.substr(0, sp));
    const Cmd* cmd = nullptr;
    for (const Cmd& c : kCmds) if (c.name == cmdName) { cmd = &c; break; }
    if (!cmd) return;

    const std::string rest = src.substr(sp + 1);
    r.regionStart = sp + 1;

    if (cmd->fn == CmdWeapon) {
        // whole rest is the (possibly multi-word) weapon name; stop once a number was typed
        if (!RestHasNumber(rest)) {
            const std::string n = Norm(rest);
            for (const auto& w : kWeapons)
                if (std::string_view(w.name).starts_with(n))
                    r.items.push_back({ w.name, "id " + std::to_string(w.id) });
            r.completable = true;
        }
    }
    else if (cmd->fn == CmdVeh) {
        const size_t lastSp = rest.rfind(' ');
        if (lastSp == std::string::npos) {
            const std::string pre = ToLower(rest);
            for (int i = kFirstVehicle; i <= kLastVehicle; ++i) {
                if (IsTrainModel(i)) continue;
                CBaseModelInfo* mi = CModelInfo::ms_modelInfoPtrs[i];
                if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_VEHICLE) continue;
                auto* vmi = reinterpret_cast<CVehicleModelInfo*>(mi);
                // m_szGameName is a fixed 8-byte buffer and is NOT always null-terminated
                const size_t len = strnlen(vmi->m_szGameName, 8);
                if (!len) continue;
                const std::string name = ToLower(std::string_view(vmi->m_szGameName, len));
                if (name.starts_with(pre)) r.items.push_back({ name, "id " + std::to_string(i) });
            }
            r.completable = true;
        } else {
            r.regionStart = sp + 1 + lastSp + 1;
            const std::string pre = ToLower(rest.substr(lastSp + 1));
            if (std::string_view("nitro").starts_with(pre)) r.items.push_back({ "nitro", "add nitro" });
            r.completable = true;
        }
    }
    else if (cmd->fn == CmdWalkStyle) {
        if (rest.find(' ') == std::string::npos) {
            const std::string pre = ToLower(rest);
            for (const WalkDef& w : kWalkGroups)
                if (w.name.starts_with(pre)) r.items.push_back({ std::string(w.name), w.id == 54 ? "default" : "" });
            if (std::string_view("off").starts_with(pre)) r.items.push_back({ "off", "back to default" });
            r.completable = true;
        }
    }
    else if (cmd->fn == CmdDoor) {
        if (rest.find(' ') == std::string::npos) {
            static constexpr const char* kDoors[][2] = {
                { "-1", "all doors" }, { "0", "bonnet" }, { "1", "boot" },
                { "2", "front left" }, { "3", "front right" },
                { "4", "rear left" },  { "5", "rear right" },
            };
            for (const auto& d : kDoors)
                if (std::string_view(d[0]).starts_with(rest)) r.items.push_back({ d[0], d[1] });
            r.completable = true;
        }
    }
    else if (cmd->fn == CmdStat) {
        if (rest.find(' ') == std::string::npos) {
            const std::string n = Norm(rest);
            for (const auto& d : kStats)
                if (std::string_view(d.name).starts_with(n)) r.items.push_back({ d.name, "id " + std::to_string(d.id) });
            r.completable = true;
        }
    }
    else if (cmd->fn == CmdBody) {
        const size_t sp2 = rest.find(' ');
        if (sp2 == std::string::npos) {                                    // 1st arg: body type
            const std::string n = Norm(rest);
            for (const auto& d : kBodyTypes)
                if (std::string_view(d.name).starts_with(n)) r.items.push_back({ d.name, "type " + std::to_string(d.id) });
            r.completable = true;
        } else {                                                           // 2nd arg: index / off
            const int type = ResolveBodyType(std::string_view(rest).substr(0, sp2));
            const std::string tail = rest.substr(sp2 + 1);
            if (type >= 0 && tail.find(' ') == std::string::npos) {
                r.regionStart = sp + 1 + sp2 + 1;
                if (std::string_view("off").starts_with(ToLower(tail))) r.items.push_back({ "off", "take it off / default" });
                const ClothTable t = GetClothTable(type);
                for (size_t i = 0; i < t.n; ++i) {
                    const std::string idx = std::to_string(i);
                    if (std::string_view(idx).starts_with(tail))
                        r.items.push_back({ idx, std::string(t.items[i].tex) + " / " + t.items[i].model });
                }
                r.completable = true;
            }
        }
    }
    else if (cmd->fn == CmdAction) {
        if (rest.find(' ') == std::string::npos) {
            const std::string pre = ToLower(rest);
            for (const auto& d : kActions)
                if (std::string_view(d.name).starts_with(pre)) r.items.push_back({ d.name, d.desc });
            if (std::string_view("stop").starts_with(pre)) r.items.push_back({ "stop", "end the animation" });
            r.completable = true;
        }
    }
    else if (cmd->fn == CmdHue) {
        if (rest.find(' ') == std::string::npos && std::string_view("off").starts_with(ToLower(rest)))
            r.items.push_back({ "off", "remove tint" });
        r.completable = true;
    }
    else if (cmd->fn == CmdDb) {
        if (rest.find(' ') == std::string::npos && std::string_view("n").starts_with(rest))
            r.items.push_back({ "n", "next drive-by weapon" });
        r.completable = true;
    }

    // nothing to complete -> just show the usage line (grey, not completable)
    if (r.items.empty()) {
        r.completable = false;
        if (cmd->usage && *cmd->usage) {
            std::string u = "usage: ";
            u += cmd->name;
            u += ' ';
            u += cmd->usage;
            r.items.push_back({ std::move(u), "" });
        }
    }
}

} // namespace

const SuggestResult& GetSuggestions(const std::string& input) {
    static SuggestResult cache;
    static std::string cacheKey = "\x01";

    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string& src = cycling ? gTab.base : input;

    static unsigned rev = 0;
    if (src != cacheKey) { BuildSuggestions(src, cache); cache.revision = ++rev; cacheKey = src; }
    cache.selected = cycling ? gTab.cycle : -1;
    return cache;
}

bool CompleteCommand(std::string& input, bool reverse) {
    if (input.empty()) return false;

    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string src = cycling ? gTab.base : input;

    SuggestResult r;
    BuildSuggestions(src, r);
    if (!r.completable || r.items.empty()) return false;

    const std::string head = src.substr(0, r.regionStart);
    const std::string cur  = src.substr(r.regionStart);

    std::string out;
    int cycle = -1;
    bool keepState = true;

    if (r.items.size() == 1) {
        out = head + r.items[0].text + " ";
        keepState = false;                       // done - next arg gets its own popup
    } else {
        std::vector<std::string> texts;
        texts.reserve(r.items.size());
        for (const auto& it : r.items) texts.push_back(it.text);
        const std::string lcp = GetLongestCommonPrefix(texts);

        if (!cycling && !reverse && lcp.size() > cur.size()) {
            out = head + lcp;                    // first Tab: extend to the common prefix
        } else {
            const int n = (int)r.items.size();   // further Tabs: cycle through the matches
            if (reverse)                          // Shift+Tab: backwards (from the start -> last item)
                cycle = cycling ? ((gTab.cycle <= 0 ? n : gTab.cycle) - 1) : n - 1;
            else
                cycle = cycling ? (gTab.cycle + 1) % n : 0;
            out = head + r.items[cycle].text + " ";
        }
    }

    if (out == input) return false;

    if (keepState) { gTab.base = src; gTab.lastOut = out; gTab.cycle = cycle; }
    else           { gTab.base.clear(); gTab.lastOut.clear(); gTab.cycle = -1; }

    input = out;
    return true;
}

// ---------------------------------------------------------------- job runner

bool gJobActive = false;

void ProcessJobs() {
    if (!gJobActive) return;
    if (GameBusy()) return;                       // paused / menu: just wait

    const Job& j = gJob;
    bool ready = false;
    switch (j.kind) {
        case JobKind::Ped:
        case JobKind::Vehicle: ready = ModelLoaded(j.model); break;
        case JobKind::Skin:    ready = CStreaming::HasSpecialCharLoaded(kSpecialSlot) && ModelLoaded(j.model); break;
        case JobKind::Weapon:  ready = AllLoaded(j.wait, j.nWait); break;
        case JobKind::Action:  ready = Command<Commands::HAS_ANIMATION_LOADED>(kActions[j.ammo].block); break;
        default: break;
    }

    std::string warn;
    if (!ready) {
        if (GetTickCount64() <= j.deadline) return;                       // keep waiting
        // timed out. A weapon whose primary model made it can still be given.
        const bool primaryOk = j.kind == JobKind::Weapon && j.nWait > 0 && ModelLoaded(j.wait[0]);
        if (!primaryOk) {
            const Job failed = std::move(gJob);
            gJobActive = false;
            if (failed.kind == JobKind::Skin) CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
            Err("error: " + failed.label + " failed to load (timeout)");
            return;
        }
        warn = " (secondary model unavailable)";
    }

    const Job done = std::move(gJob);             // take it out first: finishing may arm a new job
    gJobActive = false;

    CPlayerPed* p = FindPlayerPed(0);
    if (!p || p->m_fHealth <= 0.0f) return;

    switch (done.kind) {
        case JobKind::Ped:
            SwapPlayerModel(p, done.model);
            CStreaming::SetModelIsDeletable(done.model);
            Ok("model -> " + std::to_string(done.model));
            break;
        case JobKind::Skin:
            SwapPlayerModel(p, done.model);
            AddToHistory("applied " + done.label, kColGreen);
            break;
        case JobKind::Weapon:
            if (done.ammo > 0) p->GiveWeapon(done.weapon, done.ammo, true);
            p->SetCurrentWeapon(done.weapon);
            if (done.ammo > 0)
                Ok("weapon -> " + std::to_string((int)done.weapon) + " (ammo " + std::to_string(done.ammo) + ")" + warn);
            break;
        case JobKind::Vehicle:
            CCheat::VehicleCheat(done.model);     // model is resident, so this is instant
            if (done.ammo) if (CVehicle* v = GetPlayerVehicle()) v->AddVehicleUpgrade(1010);
            Ok("spawned " + std::to_string(done.model));
            break;
        case JobKind::Action:
            StartAction(p, kActions[done.ammo]);
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- action watcher / walk hook installer

bool gActionActive = false;

// Only runs while an action is playing: moving the stick ends it (TASK_PLAY_ANIM with an
// infinite time would otherwise keep the player frozen).
void ProcessActionWatch() {
    if (gOpen) return;                                   // typing must not cancel it
    CPlayerPed* p = FindPlayerPed(0);
    if (!p || p->m_fHealth <= 0.0f || FindPlayerVehicle(-1, false)) { gActionActive = false; return; }
    const CPad* pad = CPad::GetPad(0);
    if (std::abs((int)pad->NewState.LeftStickX) > 40 || std::abs((int)pad->NewState.LeftStickY) > 40) {
        Command<Commands::CLEAR_CHAR_TASKS>(CPools::GetPedRef(p));
        gActionActive = false;
    }
}

// Finds every direct call to CPlayerPed::ProcessAnimGroups (0x6098F0) in the exe's code and
// points it at HookProcessAnimGroups. Original function stays intact and is called by the hook.
bool InstallWalkHook() {
    constexpr uintptr_t kTarget = 0x6098F0, kBegin = 0x401000, kEnd = 0x857000;
    int found = 0;
    for (uintptr_t a = kBegin; a + 5 <= kEnd; ++a) {
        if (*reinterpret_cast<const unsigned char*>(a) != 0xE8) continue;      // CALL rel32
        const int rel = *reinterpret_cast<const int*>(a + 1);
        if ((uintptr_t)(a + 5 + (uintptr_t)(intptr_t)rel) != kTarget) continue;
        patch::RedirectCall((unsigned int)a, reinterpret_cast<void*>(&HookProcessAnimGroups));
        ++found;
    }
    gWalkHooked = found > 0;
    return gWalkHooked;
}

void ExecuteCommand() {
    if (gInput.empty()) return;

    const std::string line = std::move(gInput);
    gInput.clear();
    gTab.lastOut.clear(); gTab.base.clear(); gTab.cycle = -1;

    AddToHistory("> " + line, kColGrey);

    if (gCmdHistory.empty() || gCmdHistory.back() != line) {
        gCmdHistory.push_back(line);
        if (gCmdHistory.size() > kMaxCmdHistory) gCmdHistory.erase(gCmdHistory.begin());
    }
    gHistoryIndex = -1;

    const Args a = Tokenize(line);
    if (a.n == 0) return;
    const std::string cmd = ToLower(a[0]);

    try {
        for (const Cmd& c : kCmds) {
            if (c.name == cmd) { c.fn(a); return; }
        }
        AddToHistory("unknown command: " + cmd, kColRed);
    } catch (...) {
        AddToHistory("error: command failed", kColRed);
    }
}
