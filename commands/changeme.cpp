#include "cmd.h"
using namespace cmd;
namespace {
    void CmdChangeMe(const Args & a) {
        int id;
        if (!ParseInt(a[1], id)) {
            Usage("changeme <ped_id>");
            return;
        }
        if (id < 0 || id >= kMaxModels) {
            Err("error: id out of bounds");
            return;
        }
        CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[id];
        if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_PED) {
            Err("error: not a ped model");
            return;
        }
        CPlayerPed * p = RequirePlayer();
        if (!p)return;
        if (id == 0) {
            SwapPlayerModel(p, 0);
            const bool voiced0 = RefreshPlayerVoice(p, 0);
            Ok(std::string("model -> 0") + (voiced0 ? " (voice updated)" : ""));
            return;
        }
        CStreaming::RequestModel(id, GAME_REQUIRED);
        Job j;
        j.kind = JobKind::Ped;
        j.model = id;
        j.label = "model " + std::to_string(id);
        ArmJob(std::move(j), 5000);
        ProcessJobs();
        AnnounceLoading();
    }
}

SA_COMMAND("changeme", CmdChangeMe, "<ped_id>", nullptr);
