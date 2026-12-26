// SPDX-License-Identifier: GPL-3.0-or-later
// Scoped adapter. Never replace RuleINI, the scenario INI, or shared game data.
namespace {
struct CampaignRecords {
    const YR_SidebarConfigV2& original;
    YR_SidebarConfigV2 view;
    std::unique_ptr<INIClass> rules;
    unsigned mission{},hard{};

    explicit CampaignRecords(const YR_SidebarConfigV2& cfg)
        :original(cfg),view{cfg.side,this,Read,cfg.localize ? Localize : nullptr} {}

    bool Load() {
        if (Session.Type!=GAME_NORMAL) return true;
        std::wstring path(32768,L'\0');
        const DWORD n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
        if (!n || n>=path.size()) return false;
        path.resize(n);
        const auto pos=path.find_last_of(L"\\/");
        if (pos==path.npos) return false;
        path.resize(pos+1);
        const auto spawn=path+L"spawn.ini";
        auto setting=[&](const wchar_t* name) {
            return GetPrivateProfileIntW(L"AccountAchievements",name,0,spawn.c_str());
        };
        if (setting(L"CampaignRules")!=1) return true;
        mission=setting(L"CampaignMission");
        hard=setting(L"CampaignHard")==1;
        // UTF-8 text, resolved relative to the executable even under a launcher.
        path+=L"Resources\\AchievementsRules.ini";
        std::unique_ptr<FILE,decltype(&fclose)> file(_wfopen(path.c_str(),L"rb"),fclose);
        if (!file || _fseeki64(file.get(),0,SEEK_END)) return false;
        const auto bytes=_ftelli64(file.get());
        if (bytes<=0 || bytes>INT_MAX || _fseeki64(file.get(),0,SEEK_SET)) return false;
        std::vector<unsigned char> text(static_cast<size_t>(bytes));
        if (fread(text.data(),1,text.size(),file.get())!=text.size()) return false;
        const int skip=bytes>=3 && !memcmp(text.data(),"\xef\xbb\xbf",3) ? 3 : 0;
        if (skip==bytes) return false;
        BufferStraw source(text.data()+skip,int(bytes)-skip);
        rules=std::make_unique<INIClass>();
        return rules->Load(source)!=0;
    }

    static const wchar_t* __cdecl Localize(void* raw,const char* key) {
        const auto& cfg=static_cast<CampaignRecords*>(raw)->original;
        return cfg.localize(cfg.context,key);
    }
    static int32_t __cdecl Read(void* raw,uint32_t layer,const char* section,const char* key,
                                char* out,uint32_t capacity) {
        if (!raw || !section || !key || !out || !capacity || capacity>INT_MAX) return 0;
        auto& a=*static_cast<CampaignRecords*>(raw);
        const auto& cfg=a.original;
        const bool context=!_stricmp(section,"AchievementSystem") && !_strnicmp(key,"Context.",8);
        if (layer==YR_INI_MAP && a.rules) {
            if (context && (!_stricmp(key+8,"CampaignMission") || !_stricmp(key+8,"CampaignHard"))) {
                const unsigned value=!_stricmp(key+8,"CampaignMission") ? a.mission : a.hard;
                return snprintf(out,capacity,"%u",value);
            }
            if (context && a.rules->Is_Present("AchievementContext",key+8))
                return a.rules->Get_String("AchievementContext",key+8,"",out,int(capacity));
            if (a.rules->Is_Present(section,key))
                return a.rules->Get_String(section,key,"",out,int(capacity));
        }
        if (context) {
            const auto n=cfg.read(cfg.context,layer,"AchievementContext",key+8,out,capacity);
            if (n) return n;
        }
        return cfg.read(cfg.context,layer,section,key,out,capacity);
    }
    static void __cdecl Visit(void* raw,uint32_t layer,const char* section,YR_EntryVisitV1 visit,void* data) {
        if (!raw || !visit || !section) return;
        auto& a=*static_cast<CampaignRecords*>(raw);
        IniKeys()->keys(a.original.context,layer,section,visit,data);
        // Enumerate only the requested registry or condition section at configure.
        // The consumer resolves overridden keys through Read and deduplicates IDs.
        if (layer==YR_INI_MAP && a.rules) {
            if (auto* s=a.rules->Find_Section(section))
                for (auto* it=s->EntryList.First();it && it->Is_Valid();it=it->Next())
                    if (it->Entry) visit(data,it->Entry);
        }
    }
};
}
