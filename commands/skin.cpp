#include "cmd.h"
using namespace cmd;
namespace {
    void CmdSkin(const Args & a) {
        if (!a.Has(1)) {
            Usage("skin <special_name>");
            return;
        }
        if (a[1].size() > 7) {
            Err("error: special actor name must be <= 7 chars (e.g. tenpen, sweet, ryder)");
            return;
        }
        const std::string name = ToLower(a[1]);
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        const int modelId = kSpecialBaseId + kSpecialSlot;
        if (p->m_nModelIndex == modelId) {
            SwapPlayerModel(p, 0);
        }
        CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
        CStreaming::RequestSpecialChar(kSpecialSlot, name.c_str(), GAME_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
        if (!CStreaming::HasSpecialCharLoaded(kSpecialSlot) || !ModelLoaded(modelId)) {
            CStreaming::SetSpecialCharIsDeletable(kSpecialSlot);
            Err("error: special actor '" + name + "' not found");
            return;
        }
        SwapPlayerModel(p, modelId);
        AddToHistory("skin applied -> " + name, kColGreen);
    }
}

SA_COMMAND("skin", CmdSkin, "<special_name>   e.g. tenpen, sweet, ryder", nullptr);
