#include "terminal.h"

// Rendering budget notes (this file is the only per-frame cost of the plugin):
//  * nothing at all runs while the terminal is closed and the fps counter is off
//    (main.cpp doesn't even call DrawOverlay then)
//  * all text of a frame goes through ONE ID3DXSprite Begin/End -> one state-block
//    save/restore and one batched draw instead of one per DrawText call
//  * glyphs are pre-rendered into the font texture at creation (no first-use stalls)
//  * popup layout / text measurement is cached and only recomputed when the suggestion
//    list or the highlighted entry changes
//  * no per-frame heap allocation: prompt / fps strings are reused buffers

static ID3DXFont*   g_pFont   = nullptr;
static ID3DXSprite* g_pSprite = nullptr;

// ------------------------------------------------------------------ saturation post-process
//
// A gamma ramp works per colour channel, so saturation (which mixes channels) can't be done
// there. This is a tiny full-screen pass: resolve the backbuffer into a texture, draw one quad
// with a 3-instruction pixel shader. It only exists while saturation != 100%: at 100% nothing
// is created, nothing runs and no GPU memory is held.

float gSaturation = 1.0f;

namespace {

IDirect3DTexture9*     gPfTex   = nullptr;
IDirect3DSurface9*     gPfSurf  = nullptr;
IDirect3DPixelShader9* gPfPs    = nullptr;
IDirect3DStateBlock9*  gPfState = nullptr;
UINT gPfW = 0, gPfH = 0;
bool gPfFailed = false;

void PostFxRelease() {
    if (gPfState) { gPfState->Release(); gPfState = nullptr; }
    if (gPfPs)    { gPfPs->Release();    gPfPs = nullptr; }
    if (gPfSurf)  { gPfSurf->Release();  gPfSurf = nullptr; }
    if (gPfTex)   { gPfTex->Release();   gPfTex = nullptr; }
}

bool PostFxCreate(IDirect3DDevice9* dev) {
    IDirect3DSurface9* bb = nullptr;
    if (FAILED(dev->GetRenderTarget(0, &bb)) || !bb) return false;
    D3DSURFACE_DESC d;
    bb->GetDesc(&d);
    bb->Release();
    gPfW = d.Width; gPfH = d.Height;

    if (FAILED(dev->CreateTexture(gPfW, gPfH, 1, D3DUSAGE_RENDERTARGET, d.Format, D3DPOOL_DEFAULT, &gPfTex, nullptr))) return false;
    if (FAILED(gPfTex->GetSurfaceLevel(0, &gPfSurf))) return false;

    static const char kSrc[] =
        "sampler2D s0 : register(s0);\n"
        "float4 k : register(c0);\n"
        "float4 main(float2 uv : TEXCOORD0) : COLOR {\n"
        "  float4 c = tex2D(s0, uv);\n"
        "  float l = dot(c.rgb, float3(0.299, 0.587, 0.114));\n"
        "  c.rgb = lerp(float3(l, l, l), c.rgb, k.x);\n"
        "  return c;\n"
        "}\n";
    ID3DXBuffer* code = nullptr;
    ID3DXBuffer* err = nullptr;
    const HRESULT hr = D3DXCompileShader(kSrc, (UINT)(sizeof(kSrc) - 1), nullptr, nullptr, "main", "ps_2_0", 0, &code, &err, nullptr);
    if (err) err->Release();
    if (FAILED(hr) || !code) return false;
    const HRESULT hr2 = dev->CreatePixelShader(reinterpret_cast<const DWORD*>(code->GetBufferPointer()), &gPfPs);
    code->Release();
    if (FAILED(hr2)) return false;

    // one persistent state block: Capture() before our draw, Apply() after, so RenderWare's
    // cached device state is left exactly as it was
    return SUCCEEDED(dev->CreateStateBlock(D3DSBT_ALL, &gPfState));
}

} // namespace

void SetSaturation(float v) {
    gSaturation = std::clamp(v, 0.0f, 3.0f);
    gPfFailed = false;
    if (gSaturation == 1.0f) PostFxRelease();      // give the GPU memory back
}

void DrawPostFx() {
    if (gSaturation == 1.0f || gPfFailed) return;
    IDirect3DDevice9* dev = reinterpret_cast<IDirect3DDevice9*>(RwD3D9GetCurrentD3DDevice());
    if (!dev) return;

    if (!gPfPs && !PostFxCreate(dev)) {
        PostFxRelease();
        gPfFailed = true;
        gSaturation = 1.0f;
        AddToHistory("error: saturation shader could not be created on this GPU", kColRed);
        return;
    }

    IDirect3DSurface9* bb = nullptr;
    if (FAILED(dev->GetRenderTarget(0, &bb)) || !bb) return;
    const bool ok = SUCCEEDED(dev->StretchRect(bb, nullptr, gPfSurf, nullptr, D3DTEXF_NONE));
    bb->Release();
    if (!ok) return;

    gPfState->Capture();

    dev->SetVertexShader(nullptr);
    dev->SetPixelShader(gPfPs);
    dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    dev->SetTexture(0, gPfTex);
    dev->SetRenderState(D3DRS_ZENABLE, FALSE);
    dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    dev->SetRenderState(D3DRS_LIGHTING, FALSE);
    dev->SetRenderState(D3DRS_FOGENABLE, FALSE);
    dev->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);

    const float k[4] = { gSaturation, 0.0f, 0.0f, 0.0f };
    dev->SetPixelShaderConstantF(0, k, 1);

    const float w = (float)gPfW, h = (float)gPfH;
    struct V { float x, y, z, rhw, u, v; };
    const V quad[4] = {                       // -0.5: exact texel/pixel alignment in D3D9
        { -0.5f,    -0.5f,    0.0f, 1.0f, 0.0f, 0.0f },
        { w - 0.5f, -0.5f,    0.0f, 1.0f, 1.0f, 0.0f },
        { -0.5f,    h - 0.5f, 0.0f, 1.0f, 0.0f, 1.0f },
        { w - 0.5f, h - 0.5f, 0.0f, 1.0f, 1.0f, 1.0f },
    };
    dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(V));

    gPfState->Apply();
}

void InitFont() {
    if (g_pFont) return;
    IDirect3DDevice9* device = reinterpret_cast<IDirect3DDevice9*>(RwD3D9GetCurrentD3DDevice());
    if (!device) return;
    if (FAILED(D3DXCreateFontA(device, 14, 0, FW_NORMAL, 1, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, "Arial", &g_pFont))) {
        g_pFont = nullptr;
        return;
    }
    g_pFont->PreloadCharacters(32, 126);                 // all printable ASCII, once
    if (FAILED(D3DXCreateSprite(device, &g_pSprite))) g_pSprite = nullptr;   // optional
}

void DestroyFont() {
    PostFxRelease();                                     // default-pool resources must go before a device reset
    if (g_pSprite) { g_pSprite->Release(); g_pSprite = nullptr; }
    if (g_pFont)   { g_pFont->Release();   g_pFont = nullptr; }
}

static int MeasureText(const std::string& s) {
    if (s.empty()) return 0;
    RECT r = { 0, 0, 0, 0 };
    g_pFont->DrawTextA(nullptr, s.c_str(), (INT)s.size(), &r, DT_CALCRECT | DT_SINGLELINE, 0);
    return (int)(r.right - r.left);
}

static void DrawLabel(const std::string& s, int x, int y, D3DCOLOR col) {
    if (s.empty()) return;
    RECT r = { x, y, x + 2000, y + 32 };
    g_pFont->DrawTextA(g_pSprite, s.c_str(), (INT)s.size(), &r, DT_LEFT | DT_TOP | DT_NOCLIP, col);
}

// ------------------------------------------------------------------ popup layout cache

namespace {
constexpr size_t kMaxShown = 8;
constexpr int kPad = 6, kLine = 16, kGap = 16;

struct PopupLayout {
    unsigned revision = ~0u;
    int selected = -2;
    size_t first = 0, shown = 0;
    int wText = 0, wHint = 0, w = 0, h = 0;
    std::string more;
    bool valid = false;
} gPopup;

void UpdatePopupLayout(const SuggestResult& sr) {
    if (gPopup.valid && gPopup.revision == sr.revision && gPopup.selected == sr.selected) return;

    gPopup.revision = sr.revision;
    gPopup.selected = sr.selected;

    const size_t total = sr.items.size();
    gPopup.shown = std::min(total, kMaxShown);
    gPopup.first = (sr.selected >= (int)gPopup.shown) ? (size_t)sr.selected - gPopup.shown + 1 : 0;

    gPopup.wText = gPopup.wHint = 0;
    for (size_t i = gPopup.first; i < gPopup.first + gPopup.shown; ++i) {
        gPopup.wText = std::max(gPopup.wText, MeasureText(sr.items[i].text));
        gPopup.wHint = std::max(gPopup.wHint, MeasureText(sr.items[i].hint));
    }

    gPopup.more.clear();
    if (total > gPopup.shown)
        gPopup.more = "... " + std::to_string(total - gPopup.shown) + " more (Tab cycles)";

    int w = gPopup.wText + (gPopup.wHint ? kGap + gPopup.wHint : 0);
    w = std::max(w, MeasureText(gPopup.more)) + kPad * 2;
    gPopup.w = std::min(w, (int)RsGlobal.maximumWidth - 30);

    const int lines = (int)gPopup.shown + (gPopup.more.empty() ? 0 : 1);
    gPopup.h = lines * kLine + kPad * 2;
    gPopup.valid = true;
}

// ------------------------------------------------------------------ fps counter

char gFpsText[16] = "FPS --";

void UpdateFps() {
    static ULONGLONG last = GetTickCount64();
    static unsigned frames = 0;
    ++frames;
    const ULONGLONG now = GetTickCount64();
    if (now - last >= 500) {
        std::snprintf(gFpsText, sizeof(gFpsText), "FPS %.0f", frames * 1000.0f / (float)(now - last));
        frames = 0;
        last = now;
    }
}

} // namespace

// ------------------------------------------------------------------ main overlay

void DrawOverlay() {
    if (!g_pFont) { InitFont(); if (!g_pFont) return; }

    const bool open = gOpen;
    if (gShowFps) UpdateFps();

    const float width  = (float)RsGlobal.maximumWidth;
    const float height = (float)RsGlobal.maximumHeight * 0.25f;

    const SuggestResult* sr = nullptr;
    const float px = 15.0f, py = height + 4.0f;

    // ---- phase 1: flat rectangles (cheap immediate 2D), BEFORE the text so text is on top
    if (open) {
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, width, height), CRGBA(0, 0, 0, 255));

        sr = &GetSuggestions(gInput);
        if (!sr->items.empty()) {
            UpdatePopupLayout(*sr);
            const float w = (float)gPopup.w, h = (float)gPopup.h;
            CSprite2d::DrawRect(CRect(px - 1.0f, py - 1.0f, px + w + 1.0f, py + h + 1.0f), CRGBA(90, 90, 90, 255));
            CSprite2d::DrawRect(CRect(px, py, px + w, py + h), CRGBA(10, 10, 10, 245));
        } else {
            sr = nullptr;
        }
    }

    // ---- phase 2: all text in a single sprite batch
    if (g_pSprite) g_pSprite->Begin(D3DXSPRITE_ALPHABLEND);

    if (open) {
        RECT rect = { 15, 15, (LONG)width - 15, (LONG)height - 15 };
        for (const auto& [color, text] : gHistory) {
            g_pFont->DrawTextA(g_pSprite, text.c_str(), (INT)text.size(), &rect,
                               DT_LEFT | DT_TOP | DT_NOCLIP, color);
            rect.top += 18;
        }

        // prompt is only rebuilt when the input or the cursor blink actually changes
        static std::string prompt, lastIn;
        static bool lastBlink = false, primed = false;
        const bool blink = ((GetTickCount64() / 500) & 1) != 0;
        if (!primed || blink != lastBlink || gInput != lastIn) {
            prompt.assign("> ");
            prompt += gInput;
            if (blink) prompt += '_';
            lastIn = gInput;
            lastBlink = blink;
            primed = true;
        }
        g_pFont->DrawTextA(g_pSprite, prompt.c_str(), (INT)prompt.size(), &rect,
                           DT_LEFT | DT_TOP | DT_NOCLIP, kColWhite);

        if (sr) {
            int ty = (int)py + kPad;
            for (size_t i = gPopup.first; i < gPopup.first + gPopup.shown; ++i) {
                const bool selected = (int)i == sr->selected;
                const D3DCOLOR col = selected ? kColGreen : (sr->completable ? kColWhite : kColGrey);
                DrawLabel(sr->items[i].text, (int)px + kPad, ty, col);
                DrawLabel(sr->items[i].hint, (int)px + kPad + gPopup.wText + kGap, ty, kColGrey);
                ty += kLine;
            }
            DrawLabel(gPopup.more, (int)px + kPad, ty, kColGrey);
        }
    }

    if (gShowFps) {
        RECT r = { (LONG)width - 90, 8, (LONG)width, 30 };
        g_pFont->DrawTextA(g_pSprite, gFpsText, -1, &r, DT_LEFT | DT_TOP | DT_NOCLIP, kColGreen);
    }

    if (g_pSprite) g_pSprite->End();
}
