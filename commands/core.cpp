#include "cmd.h"
using namespace cmd;
bool gKeepOpen = false;
bool gJobActive = false;
namespace cmd {
    Args Tokenize(std::string_view s) {
        Args a;
        size_t i = 0;
        while (i < s.size() && a.n < 6) {
            while (i < s.size() && s[i] == ' ')++i;
            const size_t start = i;
            while (i < s.size() && s[i] != ' ')++i;
            if (i > start)a.v[a.n++] = s.substr(start, i - start);
        }
        return a;
    }
    void Err(const std::string & m) {
        AddToHistory(m, kColRed);
    }
    void Ok(const std::string & m) {
        AddToHistory(m, kColWhite);
    }
    void Usage(const char *u) {
        AddToHistory(std::string("usage: ") + u, kColRed);
    }
    bool GameBusy() {
        return FrontEndMenuManager.m_bMenuActive || CTimer::m_UserPause || CTimer::m_CodePause || CCutsceneMgr::ms_running;
    }
    CPlayerPed * RequirePlayer(unsigned flags = 0) {
        if (GameBusy()) {
            Err("error: not available while paused/menu/cutscene");
            return nullptr;
        }
        CPlayerPed * p = FindPlayerPed(0);
        if (!p) {
            Err("error: player not found");
            return nullptr;
        }
        if (!(flags & kAllowDead) && p->m_fHealth <= 0.0f) {
            Err("error: player is dead");
            return nullptr;
        }
        if (!(flags & kAllowVehicle) && FindPlayerVehicle( -1, false)) {
            Err("error: exit the vehicle first");
            return nullptr;
        }
        return p;
    }
    CVehicle * RequireVehicle() {
        CVehicle * v = GetPlayerVehicle();
        if (!v)Err("error: not in a vehicle");
        return v;
    }
    bool HasModelInfo(int id) {
        return id > 0 && id < kMaxModels && CModelInfo::ms_modelInfoPtrs[id] != nullptr;
    }
    bool ModelLoaded(int id) {
        return id >= 0 && id < kMaxModels && CModelInfo::ms_modelInfoPtrs[id] && CStreaming::ms_aInfoForModel[id].m_nLoadState == LOADSTATE_LOADED;
    }
    Job gJob;
    void ArmJob(Job && j, unsigned timeoutMs) {
        j.deadline = GetTickCount64() + timeoutMs;
        gJob = std::move(j);
        gJobActive = true;
    }
    void AnnounceLoading() {
        if (gJobActive && !gJob.label.empty())AddToHistory("loading " + gJob.label + "...", kColGrey);
    }
    bool AllLoaded(const int *ids, int n) {
        for (int i = 0; i < n; ++i)if (!ModelLoaded(ids[i]))return false;
        return true;
    }
    int RequestWeaponModels(eWeaponType type, int out[3]) {
        CWeaponInfo * wi = CWeaponInfo::GetWeaponInfo(type);
        if (!wi)return 0;
        int n = 0;
        auto add = [ & ](int id) {
            if (HasModelInfo(id) && std::find(out, out + n, id) == out + n)out[n++] = id;
        };
        add(wi->m_nModelId);
        add(wi->m_nModelId2);
        if (type == WEAPONTYPE_MINIGUN) {
            int idx = -1;
            if (CModelInfo::GetModelInfo("minigun2", &idx))add(idx);
        }
        for (int i = 0; i < n; ++i)CStreaming::RequestModel(out[i], GAME_REQUIRED);
        return n;
    }
    void SwapPlayerModel(CPlayerPed * p, int newId) {
        const int oldId = (int)p->m_nModelIndex;
        if (oldId == newId)return;
        eWeaponType cur = WEAPONTYPE_UNARMED;
        const int slot = GetActiveWeaponSlot( *p);
        if (slot >= 0 && slot < 13)cur = p->m_aWeapons[slot].m_eWeaponType;
        p->RemoveWeaponModel( -1);
        p->SetModelIndex(newId);
        if (oldId == kSpecialBaseId + kSpecialSlot && newId != oldId) {
            CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
        }
        if (newId == 0) {
            CClothes::RebuildPlayer(p, false);
        } else {
            ReapplyMoveAnims( *p);
        }
        if (cur != WEAPONTYPE_UNARMED) {
            Job j;
            j.kind = JobKind::Weapon;
            j.weapon = cur;
            j.ammo = 0;
            j.nWait = RequestWeaponModels(cur, j.wait);
            if (AllLoaded(j.wait, j.nWait))p->SetCurrentWeapon(cur);
            else ArmJob(std::move(j), 3000);
        }
    }
    std::string Norm(std::string_view s) {
        std::string r;
        r.reserve(s.size());
        for (char c : s) {
            if (c == ' ' || c == '_' || c == '-')continue;
            r.push_back((char)std::tolower((unsigned char)c));
        }
        return r;
    }
}

namespace cmd {
    namespace {
        std::vector < CmdInfo > &Raw() {
            static std::vector < CmdInfo > v;
            return v;
        }
    }
    Registrar::Registrar(const char *name, Handler fn, const char *usage, SuggestFn suggest, bool alias) {
        Raw().push_back(CmdInfo {
            name, fn, usage, suggest, alias
        });
    }
    const std::vector < CmdInfo > &AllCommands() {
        static bool sorted = false;
        auto &v = Raw();
        if (!sorted) {
            std::stable_sort(v.begin(), v.end(), [](const CmdInfo & a, const CmdInfo & b) {
                return a.name < b.name;
            });
            sorted = true;
        }
        return v;
    }
}

namespace {
    struct TabState {
        std::string lastOut;
        std::string base;
        int cycle = -1;
    }
    gTab;
    std::string GetLongestCommonPrefix(const std::vector<std::string> &strs) {
        if (strs.empty())return "";
        std::string prefix = strs[0];
        for (size_t i = 1; i < strs.size(); ++i) {
            while (strs[i].find(prefix) != 0) {
                prefix.pop_back();
                if (prefix.empty())return "";
            }
        }
        return prefix;
    }
    void BuildSuggestions(const std::string & src, SuggestResult & r) {
        r = SuggestResult {
        };
        if (src.empty())return;
        const size_t sp = src.find(' ');
        if (sp == std::string::npos) {
            const std::string pre = ToLower(src);
            for (const CmdInfo & c : AllCommands())if (!c.alias && c.name.starts_with(pre))r.items.push_back( {
                std::string(c.name), c.usage
            });
            r.regionStart = 0;
            r.completable = true;
            return;
        }
        const std::string cmdName = ToLower(src.substr(0, sp));
        const CmdInfo * cmd = nullptr;
        for (const CmdInfo & c : AllCommands())if (c.name == cmdName) {
            cmd = &c;
            break;
        }
        if (!cmd)return;
        const std::string rest = src.substr(sp + 1);
        r.regionStart = sp + 1;
        if (cmd->suggest)cmd->suggest(rest, sp, r);
        if (r.items.empty()) {
            r.completable = false;
            if (cmd->usage && *cmd->usage) {
                std::string u = "usage: ";
                u += cmd->name;
                u += ' ';
                u += cmd->usage;
                r.items.push_back( {
                    std::move(u), ""
                });
            }
        }
    }
}

const SuggestResult & GetSuggestions(const std::string & input) {
    static SuggestResult cache;
    static std::string cacheKey = "\x01";
    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string & src = cycling ? gTab.base : input;
    static unsigned rev = 0;
    if (src != cacheKey) {
        BuildSuggestions(src, cache);
        cache.revision = ++rev;
        cacheKey = src;
    }
    cache.selected = cycling ? gTab.cycle : -1;
    return cache;
}

bool CompleteCommand(std::string & input, bool reverse) {
    if (input.empty())return false;
    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string src = cycling ? gTab.base : input;
    SuggestResult r;
    BuildSuggestions(src, r);
    if (!r.completable || r.items.empty())return false;
    const std::string head = src.substr(0, r.regionStart);
    const std::string cur = src.substr(r.regionStart);
    std::string out;
    int cycle = -1;
    bool keepState = true;
    if (r.items.size() == 1) {
        out = head + r.items[0].text + " ";
        keepState = false;
    } else {
        std::vector<std::string> texts;
        texts.reserve(r.items.size());
        for (const auto &it : r.items)texts.push_back(it.text);
        const std::string lcp = GetLongestCommonPrefix(texts);
        if (!cycling && !reverse && lcp.size() > cur.size()) {
            out = head + lcp;
        } else {
            const int n = (int)r.items.size();
            if (reverse)cycle = cycling ? ((gTab.cycle <= 0 ? n : gTab.cycle) - 1) : n - 1;
            else cycle = cycling ? (gTab.cycle + 1) % n : 0;
            out = head + r.items[cycle].text + " ";
        }
    }
    if (out == input)return false;
    if (keepState) {
        gTab.base = src;
        gTab.lastOut = out;
        gTab.cycle = cycle;
    } else {
        gTab.base.clear();
        gTab.lastOut.clear();
        gTab.cycle = -1;
    }
    input = out;
    return true;
}

bool ScrollSuggestions(std::string & input, int delta) {
    if (input.empty())return false;
    const bool cycling = !gTab.lastOut.empty() && input == gTab.lastOut;
    const std::string src = cycling ? gTab.base : input;
    SuggestResult r;
    BuildSuggestions(src, r);
    if (!r.completable || r.items.empty())return false;
    if (r.items.size() == 1)return CompleteCommand(input, false);
    const int n = (int)r.items.size();
    const int cur = cycling ? gTab.cycle : -1;
    const int from = cur >= 0 ? cur : (delta > 0 ? -1 : n);
    const int next = std::clamp(from + delta, 0, n - 1);
    if (next == cur)return false;
    const std::string out = src.substr(0, r.regionStart) + r.items[next].text + " ";
    if (out == input)return false;
    gTab.base = src;
    gTab.lastOut = out;
    gTab.cycle = next;
    input = out;
    return true;
}

void ProcessJobs() {
    if (!gJobActive)return;
    if (GameBusy())return;
    const Job & j = gJob;
    bool ready = false;
    switch (j.kind) {
        case JobKind::Ped:
        case JobKind::Vehicle:
            ready = ModelLoaded(j.model);
            break;
        case JobKind::Skin:
            ready = CStreaming::HasSpecialCharLoaded(kSpecialSlot) && ModelLoaded(j.model);
            break;
        case JobKind::Weapon:
            ready = AllLoaded(j.wait, j.nWait);
            break;
        case JobKind::Action:
            ready = ActionBlockLoaded(j.ammo);
            break;
        default:
            break;
    }
    std::string warn;
    if (!ready) {
        if (GetTickCount64() <= j.deadline)return;
        const bool primaryOk = j.kind == JobKind::Weapon && j.nWait > 0 && ModelLoaded(j.wait[0]);
        if (!primaryOk) {
            const Job failed = std::move(gJob);
            gJobActive = false;
            if (failed.kind == JobKind::Skin)CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
            Err("error: " + failed.label + " failed to load (timeout)");
            return;
        }
        warn = " (secondary model unavailable)";
    }
    const Job done = std::move(gJob);
    gJobActive = false;
    CPlayerPed * p = FindPlayerPed(0);
    if (!p || p->m_fHealth <= 0.0f)return;
    switch (done.kind) {
        case JobKind::Ped:
            SwapPlayerModel(p, done.model);
            CStreaming::SetModelIsDeletable(done.model);
            Ok("model -> " + std::to_string(done.model) + (RefreshPlayerVoice(p, done.model) ? " (voice updated)" : ""));
            break;
        case JobKind::Skin:
            SwapPlayerModel(p, done.model);
            AddToHistory("applied " + done.label, kColGreen);
            break;
        case JobKind::Weapon:
            if (done.ammo > 0)p->GiveWeapon(done.weapon, done.ammo, true);
            p->SetCurrentWeapon(done.weapon);
            if (done.ammo > 0)Ok("weapon -> " + std::to_string((int)done.weapon) + " (ammo " + std::to_string(done.ammo) + ")" + warn);
            break;
        case JobKind::Vehicle:
            CCheat::VehicleCheat(done.model);
            Ok("spawned " + std::to_string(done.model));
            break;
        case JobKind::Action:
            ActionPlay(p, done.ammo);
            break;
        default:
            break;
    }
}

void ExecuteCommand() {
    if (gInput.empty())return;
    const std::string line = std::move(gInput);
    gInput.clear();
    gTab.lastOut.clear();
    gTab.base.clear();
    gTab.cycle = -1;
    AddToHistory("> " + line, kColGrey);
    if (gCmdHistory.empty() || gCmdHistory.back() != line) {
        gCmdHistory.push_back(line);
        if (gCmdHistory.size() > kMaxCmdHistory)gCmdHistory.erase(gCmdHistory.begin());
    }
    gHistoryIndex = -1;
    const Args a = Tokenize(line);
    if (a.n == 0)return;
    const std::string cmd = ToLower(a[0]);
    try {
        for (const CmdInfo & c : AllCommands()) {
            if (c.name == cmd) {
                c.fn(a);
                return;
            }
        }
        AddToHistory("unknown command: " + cmd, kColRed);
    } catch ( ... ) {
        AddToHistory("error: command failed", kColRed);
    }
}
