#include "cmd.h"
#include <psapi.h>
#include <cpuid.h>
using namespace cmd;
namespace {
    ULONGLONG FtToU(const FILETIME & f) {
        return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime;
    }
    std::string HMS(ULONGLONG sec) {
        char b[32];
        std::snprintf(b, sizeof(b), "%02u:%02u:%02u", (unsigned)(sec / 3600), (unsigned)((sec / 60) % 60), (unsigned)(sec % 60));
        return b;
    }
    std::string CpuBrand() {
        unsigned int r[12] = {
            0
        };
        unsigned int a, b, c, d;
        if (!__get_cpuid(0x80000000u, &a, &b, &c, &d) || a < 0x80000004u)return "unknown CPU";
        for (unsigned i = 0; i < 3; ++i)__get_cpuid(0x80000002u + i, &r[i * 4], &r[i * 4 + 1], &r[i * 4 + 2], &r[i * 4 + 3]);
        std::string s(reinterpret_cast<const char * >(r), strnlen(reinterpret_cast<const char * >(r), 48));
        std::string out;
        for (char ch : s) {
            if (ch == ' ' && (out.empty() || out.back() == ' '))continue;
            out.push_back(ch);
        } while (!out.empty() && out.back() == ' ')out.pop_back();
        return out.empty() ? std::string("unknown CPU") : out;
    }
    template < class P > std::string PoolStr(const char *name, P * pool) {
        if constexpr(requires {
            pool->GetNoOfUsedSpaces(); pool->GetSize();
        }) {
            if (!pool)return std::string(name) + " n/a";
            char b[64];
            std::snprintf(b, sizeof(b), "%s %d/%d", name, (int)pool->GetNoOfUsedSpaces(), (int)pool->GetSize());
            return b;
        } else return std::string(name) + " n/a";
    }
    template < class S = CStreaming > std::string StreamMemStr() {
        if constexpr(requires {
            S::ms_memoryUsed; S::ms_memoryAvailable;
        }) {
            char b[64];
            std::snprintf(b, sizeof(b), "   mem %u / %u MB", (unsigned)(S::ms_memoryUsed >> 20), (unsigned)(S::ms_memoryAvailable >> 20));
            return b;
        } else return "";
    }
    void CmdGtaFetch(const Args & ) {
        gKeepOpen = true;
        SYSTEM_INFO si;
        GetSystemInfo( &si);
        const unsigned threads = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
        MEMORYSTATUSEX ms {
        };
        ms.dwLength = sizeof(ms);
        GlobalMemoryStatusEx( &ms);
        PROCESS_MEMORY_COUNTERS_EX pmc {
        };
        pmc.cb = sizeof(pmc);
        GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS * >( &pmc), sizeof(pmc));
        FILETIME ftCreate, ftExit, ftKernel, ftUser, ftNow;
        GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &ftKernel, &ftUser);
        GetSystemTimeAsFileTime( &ftNow);
        const ULONGLONG proc = FtToU(ftKernel) + FtToU(ftUser), now = FtToU(ftNow), start = FtToU(ftCreate);
        const double avg = now > start ? 100.0 * (double)proc / (double)(now - start) / threads : 0.0;
        static ULONGLONG prevProc = 0, prevNow = 0;
        double since = avg;
        if (prevNow && now > prevNow)since = 100.0 * (double)(proc - prevProc) / (double)(now - prevNow) / threads;
        prevProc = proc;
        prevNow = now;
        const ULONGLONG upSec = now > start ? (now - start) / 10000000ULL : 0;
        int total = 0, veh = 0, ped = 0;
        for (int i = 0; i < kMaxModels; ++i) {
            CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[i];
            if (!mi || CStreaming::ms_aInfoForModel[i].m_nLoadState != LOADSTATE_LOADED)continue;
            ++total;
            const auto t = mi->GetModelType();
            if (t == eModelInfoType::MODEL_INFO_VEHICLE)++veh;
            else if (t == eModelInfoType::MODEL_INFO_PED)++ped;
        }
        int txd = 0, col = 0, ipl = 0, ifp = 0;
        for (int i = 20000; i < 26230; ++i) {
            if (CStreaming::ms_aInfoForModel[i].m_nLoadState != LOADSTATE_LOADED)continue;
            if (i < 25000)++txd;
            else if (i < 25255)++col;
            else if (i < 25511)++ipl;
            else if (i >= 25575 && i < 25755)++ifp;
        }
        const auto ver = plugin::GetGameVersion();
        const char *vs = ver == GAME_10US_COMPACT ? "1.0 US (compact)" : ver == GAME_10US_HOODLUM ? "1.0 US (HOODLUM)" : "unsupported exe";
        char b[200];
        std::snprintf(b, sizeof(b), "gtafetch   GTA:SA %s   %dx%d   in-game %02d:%02d   running %s", vs, (int)RsGlobal.maximumWidth, (int)RsGlobal.maximumHeight, (int)CClock::ms_nGameClockHours, (int)CClock::ms_nGameClockMinutes, HMS(upSec).c_str());
        AddToHistory(b, kColGreen);
        std::snprintf(b, sizeof(b), "CPU: %s (%u threads)   game: %.1f%% avg, %.1f%% since last fetch", CpuBrand().c_str(), threads, avg, since);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "RAM: %llu / %llu MB (%lu%%)   game: %.0f MB working set, %.0f MB private", (unsigned long long)((ms.ullTotalPhys - ms.ullAvailPhys) >> 20), (unsigned long long)(ms.ullTotalPhys >> 20), (unsigned long)ms.dwMemoryLoad, (double)pmc.WorkingSetSize / 1048576.0, (double)pmc.PrivateUsage / 1048576.0);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "Address space: %.2f / %.2f GB used (32-bit process)", (double)(ms.ullTotalVirtual - ms.ullAvailVirtual) / 1073741824.0, (double)ms.ullTotalVirtual / 1073741824.0);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "Models loaded: %d   vehicles %d   peds %d   other %d", total, veh, ped, total - veh - ped);
        AddToHistory(b);
        std::snprintf(b, sizeof(b), "Streaming: TXD %d   COL %d   IPL %d   IFP %d%s", txd, col, ipl, ifp, StreamMemStr().c_str());
        AddToHistory(b);
        AddToHistory(PoolStr("peds", CPools::ms_pPedPool) + "   " + PoolStr("vehicles", CPools::ms_pVehiclePool) + "   " + PoolStr("objects", CPools::ms_pObjectPool) + "   " + PoolStr("buildings", CPools::ms_pBuildingPool));
    }
}

SA_COMMAND("gtafetch", CmdGtaFetch, "   (system + game info)", nullptr);
