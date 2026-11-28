#include "cmd.h"
using namespace cmd;
namespace {
    bool IsTrainModel(int id) {
        return id == 537 || id == 538 || id == 569 || id == 570 || id == 590;
    }
    void CmdVeh(const Args & a) {
        if (!a.Has(1)) {
            Usage("veh <id|name>");
            return;
        }
        int id = -1;
        if (IsNumber(a[1])) {
            if (!ParseInt(a[1], id))id = -1;
        } else id = GetVehicleIdByName(a[1]);
        if (id < kFirstVehicle || id > kLastVehicle) {
            Err("error: invalid vehicle id");
            return;
        }
        if (IsTrainModel(id)) {
            Err("error: trains can't be spawned");
            return;
        }
        if (!RequirePlayer(kAllowVehicle))return;
        CStreaming::RequestModel(id, GAME_REQUIRED);
        Job j;
        j.kind = JobKind::Vehicle;
        j.model = id;
        j.label = "vehicle " + std::to_string(id);
        ArmJob(std::move(j), 8000);
        ProcessJobs();
        AnnounceLoading();
    }
    void SuggestVeh(const std::string & rest, size_t sp, SuggestResult & r) {
        const size_t lastSp = rest.rfind(' ');
        if (lastSp == std::string::npos) {
            const std::string pre = ToLower(rest);
            for (int i = kFirstVehicle; i <= kLastVehicle; ++i) {
                if (IsTrainModel(i))continue;
                CBaseModelInfo * mi = CModelInfo::ms_modelInfoPtrs[i];
                if (!mi || mi->GetModelType() != eModelInfoType::MODEL_INFO_VEHICLE)continue;
                auto *vmi = reinterpret_cast<CVehicleModelInfo * >(mi);
                const size_t len = strnlen(vmi->m_szGameName, 8);
                if (!len)continue;
                const std::string name = ToLower(std::string_view(vmi->m_szGameName, len));
                if (name.starts_with(pre))r.items.push_back( {
                    name, "id " + std::to_string(i)
                });
            }
            r.completable = true;
        }
        (void)sp;
    }
}

SA_COMMAND("veh", CmdVeh, "<id|name>", SuggestVeh);
