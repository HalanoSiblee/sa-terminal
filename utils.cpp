#include "terminal.h"
#include <unordered_map>
bool gOpen = false;
std::string gInput;
std::deque<std::pair<D3DCOLOR, std::string>> gHistory;
std::vector<std::string> gCmdHistory;
int gHistoryIndex = -1;
void AddToHistory(std::string line, D3DCOLOR color) {
    gHistory.emplace_back(color, std::move(line));
    while (gHistory.size() > kMaxHistoryLines)gHistory.pop_front();
}

CVehicle * GetPlayerVehicle() {
    return FindPlayerVehicle( -1, false);
}

static bool gInputHooked = false;
void SetControlsDisabled(bool disabled) {
    if (gInputHooked)return;
    CPad::GetPad(0)->DisablePlayerControls = disabled ? 0xFF : 0;
}

void OpenTerminal() {
    gOpen = true;
    ResetInputState();
    SetControlsDisabled(true);
}

void CloseTerminal(bool clearHistory) {
    gOpen = false;
    gInput.clear();
    gHistoryIndex = -1;
    if (clearHistory)gHistory.clear();
    ResetInputState();
    SetControlsDisabled(false);
}

bool ParseInt(std::string_view s, int &out) {
    if (s.empty())return false;
    const char *end = s.data() + s.size();
    auto r = std::from_chars(s.data(), end, out);
    return r.ec == std::errc {
    }
    && r.ptr == end;
}

bool ParseFloat(std::string_view s, float &out) {
    if (s.empty())return false;
    const char *end = s.data() + s.size();
    auto r = std::from_chars(s.data(), end, out);
    return r.ec == std::errc {
    }
    && r.ptr == end && std::isfinite(out);
}

bool IsNumber(std::string_view s) {
    if (s.empty())return false;
    for (char c : s)if (c < '0' || c > '9')return false;
    return true;
}

std::string ToUpper(std::string_view s) {
    std::string r(s);
    for (char &c : r)c = (char)std::toupper((unsigned char)c);
    return r;
}

std::string ToLower(std::string_view s) {
    std::string r(s);
    for (char &c : r)c = (char)std::tolower((unsigned char)c);
    return r;
}

int GetVehicleIdByName(std::string_view name) {
    if (name.empty())return -1;
    static std::unordered_map<std::string, int> cache;
    static bool built = false;
    if (!built) {
        for (int i = 400; i <= 611; ++i) {
            CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[i];
            if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_VEHICLE)continue;
            auto *vmi = reinterpret_cast<CVehicleModelInfo * >(mi);
            const size_t len = strnlen(vmi->m_szGameName, 8);
            if (len)cache.emplace(ToUpper(std::string_view(vmi->m_szGameName, len)), i);
        }
        built = !cache.empty();
    }
    auto it = cache.find(ToUpper(name));
    return it == cache.end() ? -1 : it->second;
}

int GetWeaponIdByName(std::string_view name) {
    if (name.empty())return -1;
    std::string tmp = ToUpper(name);
    std::replace(tmp.begin(), tmp.end(), ' ', '_');
    const int id = (int)CWeaponInfo::FindWeaponType(tmp.data());
    if (id == 0 && tmp != "UNARMED")return -1;
    return id;
}

bool DoesModelExist(const std::string & name) {
    if (name.empty() || name.size() > 8)return false;
    CDirectory * dir = CStreaming::ms_pExtraObjectsDir;
    if (!dir)return false;
    unsigned int offset = 0, size = 0;
    for (const char *ext : {
        "dff", "txd"
    }) {
        char file[32];
        std::snprintf(file, sizeof(file), "%s.%s", name.c_str(), ext);
        if (!dir->FindItem(file, offset, size))return false;
    }
    return true;
}

bool gShowFps = false;
namespace {
    struct GfxCfg {
        float brightness = 1.0f, gamma = 1.0f, hue = 0.0f, hueStrength = 0.0f;
    };
    GfxCfg gCfg;
    D3DGAMMARAMP gOrig;
    bool gHaveOrig = false, gTouched = false, gViaGdi = false;
    bool IsDefaultCfg() {
        return gCfg.brightness == 1.0f && gCfg.gamma == 1.0f && gCfg.hueStrength <= 0.0f;
    }
    void IdentityRamp(D3DGAMMARAMP & r) {
        for (int i = 0; i < 256; ++i)r.red[i] = r.green[i] = r.blue[i] = (WORD)(i * 257);
    }
    void HueToRgb(float deg, float out[3]) {
        float h = std::fmod(deg, 360.0f);
        if (h < 0.0f)h += 360.0f;
        h /= 60.0f;
        const float x = 1.0f - std::fabs(std::fmod(h, 2.0f) - 1.0f);
        float r = 0, g = 0, b = 0;
        switch ((int)h) {
            case 0:
                r = 1;
                g = x;
                break;
            case 1:
                r = x;
                g = 1;
                break;
            case 2:
                g = 1;
                b = x;
                break;
            case 3:
                g = x;
                b = 1;
                break;
            case 4:
                r = x;
                b = 1;
                break;
            default:
                r = 1;
                b = x;
                break;
        }
        out[0] = r;
        out[1] = g;
        out[2] = b;
    }
    WORD ToWord(float v) {
        return (WORD)(std::clamp(v, 0.0f, 1.0f) * 65535.0f + 0.5f);
    }
    void BuildRamp(D3DGAMMARAMP & r) {
        float tint[3] = {
            1.0f, 1.0f, 1.0f
        };
        if (gCfg.hueStrength > 0.0f) {
            float rgb[3];
            HueToRgb(gCfg.hue, rgb);
            for (int c = 0; c < 3; ++c)tint[c] = 1.0f - gCfg.hueStrength * (1.0f - rgb[c]);
        }
        const float inv = 1.0f / gCfg.gamma;
        for (int i = 0; i < 256; ++i) {
            const float v = std::pow(i / 255.0f, inv) * gCfg.brightness;
            r.red[i] = ToWord(v * tint[0]);
            r.green[i] = ToWord(v * tint[1]);
            r.blue[i] = ToWord(v * tint[2]);
        }
    }
    bool IsWindowed(IDirect3DDevice9 * dev) {
        bool windowed = false;
        IDirect3DSwapChain9 * sc = nullptr;
        if (SUCCEEDED(dev->GetSwapChain(0, &sc)) && sc) {
            D3DPRESENT_PARAMETERS pp {
            };
            if (SUCCEEDED(sc->GetPresentParameters( &pp)))windowed = pp.Windowed != FALSE;
            sc->Release();
        }
        return windowed;
    }
    using GdiRampFn = BOOL(WINAPI * )(HDC, LPVOID);
    GdiRampFn GdiFn(const char *name) {
        HMODULE m = GetModuleHandleA("gdi32.dll");
        return m ? reinterpret_cast<GdiRampFn>(GetProcAddress(m, name)) : nullptr;
    }
    bool GdiSet(const D3DGAMMARAMP & r) {
        GdiRampFn fn = GdiFn("SetDeviceGammaRamp");
        HDC dc = fn ? GetDC(nullptr) : nullptr;
        if (!dc)return false;
        const BOOL ok = fn(dc, const_cast<D3DGAMMARAMP * >( &r));
        ReleaseDC(nullptr, dc);
        return ok != FALSE;
    }
    bool GdiGet(D3DGAMMARAMP & r) {
        GdiRampFn fn = GdiFn("GetDeviceGammaRamp");
        HDC dc = fn ? GetDC(nullptr) : nullptr;
        if (!dc)return false;
        const BOOL ok = fn(dc, &r);
        ReleaseDC(nullptr, dc);
        return ok != FALSE;
    }
    void CaptureOriginal(IDirect3DDevice9 * dev) {
        if (gHaveOrig)return;
        if (IsWindowed(dev))gHaveOrig = GdiGet(gOrig);
        else {
            dev->GetGammaRamp(0, &gOrig);
            gHaveOrig = true;
        }
        if (!gHaveOrig) {
            IdentityRamp(gOrig);
            gHaveOrig = true;
        }
    }
    bool Upload(const D3DGAMMARAMP & r, bool forceGdi) {
        IDirect3DDevice9 * dev = forceGdi ? nullptr : reinterpret_cast<IDirect3DDevice9 * >(RwD3D9GetCurrentD3DDevice());
        if (dev && !IsWindowed(dev)) {
            dev->SetGammaRamp(0, D3DSGR_NO_CALIBRATION, &r);
            gViaGdi = false;
            return true;
        }
        const bool ok = GdiSet(r);
        if (ok)gViaGdi = true;
        return ok;
    }
}

bool GfxApply() {
    IDirect3DDevice9 * dev = reinterpret_cast<IDirect3DDevice9 * >(RwD3D9GetCurrentD3DDevice());
    if (!dev)return false;
    CaptureOriginal(dev);
    D3DGAMMARAMP r;
    if (IsDefaultCfg())r = gOrig;
    else BuildRamp(r);
    const bool ok = Upload(r, false);
    if (ok)gTouched = true;
    return ok;
}

bool GfxSetBrightness(float v) {
    gCfg.brightness = std::clamp(v, 0.1f, 2.0f);
    return GfxApply();
}

bool GfxSetGamma(float v) {
    gCfg.gamma = std::clamp(v, 0.4f, 2.5f);
    return GfxApply();
}

bool GfxSetHue(float deg, float strength) {
    gCfg.hue = deg;
    gCfg.hueStrength = std::clamp(strength, 0.0f, 1.0f);
    return GfxApply();
}

void GfxReset() {
    gCfg = GfxCfg {
    };
    GfxApply();
}

void GfxReapply() {
    if (gTouched && !IsDefaultCfg())GfxApply();
}

void GfxShutdown() {
    if (!gTouched)return;
    gCfg = GfxCfg {
    };
    Upload(gOrig, gViaGdi);
    gTouched = false;
}

namespace {
    template < class P > void ClearMouseState(P & pad) {
        if constexpr(requires {
            std::memset( &pad.NewMouseControllerState, 0, sizeof(pad.NewMouseControllerState));
        })std::memset( &pad.NewMouseControllerState, 0, sizeof(pad.NewMouseControllerState));
    }
    void __cdecl HookUpdatePads() {
        reinterpret_cast<void(__cdecl * )()>(0x541DD0)();
        if (!gOpen)return;
        CPad * pad = CPad::GetPad(0);
        if (!pad)return;
        std::memset( &pad->NewState, 0, sizeof(pad->NewState));
        std::memset( &pad->OldState, 0, sizeof(pad->OldState));
        ClearMouseState( *pad);
    }
}

bool InstallInputHook() {
    constexpr uintptr_t kTarget = 0x541DD0, kBegin = 0x401000, kEnd = 0x857000;
    int found = 0;
    for (uintptr_t a = kBegin; a + 5 <= kEnd; ++a) {
        if ( *reinterpret_cast<const unsigned char * >(a) != 0xE8)continue;
        const int rel = *reinterpret_cast<const int * >(a + 1);
        if ((uintptr_t)(a + 5 + (uintptr_t)(intptr_t)rel) != kTarget)continue;
        patch::RedirectCall((unsigned int)a, reinterpret_cast<void * >( &HookUpdatePads));
        ++found;
    }
    gInputHooked = found > 0;
    return gInputHooked;
}
