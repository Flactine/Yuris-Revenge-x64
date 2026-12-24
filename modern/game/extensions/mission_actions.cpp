// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "mission_actions.h"
#include "ccini.h"
#include "game/common_scenario.h"
#include "rules_session.h"
#include "mission_api.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_map.h"
#include "house_actions.h"
#include "map_rules.h"
#include "service_lookup.h"
#include "persistence/policy_block.h"
#include "game/spawn_playback.h"
#include "globals.h"
#include "scenario.h"
#include "session.h"
#include "taction.h"
#include "stringtable.h"
#include <cwchar>

namespace GameExtensions::MissionActions {
namespace {
const PhobosMissionV1* LabelApi()
{
    const auto* api = Lookup<PhobosMissionV1>(PH_MISSION_SERVICE,1);
    return api && api->semantics == 1 && api->label ? api : nullptr;
}

const PhobosMissionV1* Api()
{
    const auto* api = LabelApi();
    return api && api->configure && api->format ? api : nullptr;
}

PH_MissionTimer timer{};
bool configured{}, dirty{};
wchar_t rendered[48]{};
int lastValue{};
char pending[32]{};
uint64_t pendingGeneration{};
bool nativeLabel{};
bool superSave{},quickSave{};
uint64_t quickGeneration{};
// Borrow only within one configured session. MapRules clears this binding
// before releasing its fixed variable slots. The DLL only sees scalar values.
const int32_t* watched{};
uint32_t seenInsertions{};

void BindTimer()
{
    watched = timer.mode >= 3 ? MapRules::TimerVariable(timer.mode == 4,timer.base) : nullptr;
    seenInsertions=MapRules::Insertions(timer.mode==4);
    configured = dirty = true;
}

bool MaySave()
{
    return (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) && !Session.Play &&
        !YR::Spawn::Replay::Playing() && !YR::Spawn::SaveLoadDisabled();
}
}

bool Available() { return Api() && HouseActions::Available(); }

void Clear()
{
    quickSave = false;
    quickGeneration = 0;
    superSave = false;
    timer = {};
    configured = dirty = false;
    watched = nullptr;
    pending[0] = 0;
    pendingGeneration = 0;
    nativeLabel = false;
    rendered[0] = 0;
}

void Configure(uint32_t version, const NativeSave::PolicyBlock* snapshot)
{
    Clear();
    if (version < 18) return;
    if (snapshot && snapshot->header.timerConfigured) {
        const auto& h = snapshot->header;
        timer = {int32_t(h.timerMode), h.timerBase, int32_t(h.timerReverse)};
        BindTimer();
    }
}

void Capture(NativeSave::PolicyBlock& dest)
{
    dest.header.timerConfigured = configured;
    dest.header.timerMode = timer.mode;
    dest.header.timerBase = timer.base;
    dest.header.timerReverse = timer.reverse;
}

void Execute(const TActionClass& entry)
{
    if (!MapRules::Active()) return;
    if (entry.Action == 500) {
        if (!MaySave() || !*entry.Text || strnlen(entry.Text,sizeof(pending))>=sizeof(pending)) return;
        // A corrupt legacy formatter is not an opt-in to a different one.
        const bool local=!LabelApi();
        if (local && GameModule().FindService(PH_MISSION_SERVICE,1,sizeof(uint32_t))) return;
        if (!B2::Save(B2::MapPlan(),500,entry.Text,nullptr,nullptr,Available)) return;
        nativeLabel=local;
        pendingGeneration=YR::Common::Scenario().generation;
        strcpy_s(pending,entry.Text);
    } else if (entry.Action == 513 && Available()) {
        const auto& args = entry.TriggerRect;
        if (Api()->configure(&timer,args.X,args.Y,args.Width) == 1) BindTimer();
    }
}

const wchar_t* TimerText(int seconds)
{
    if (!configured || !MapRules::Active()) return nullptr;
    if (!watched && timer.mode>=3 && seenInsertions!=MapRules::Insertions(timer.mode==4)) BindTimer();
    const int variable = watched ? *watched : 0;
    const int value = timer.mode >= 3 ? variable : seconds;
    if (dirty || lastValue != value) {
        const auto* api = Api();
        if (!api || api->format(&timer,seconds,variable,rendered,48) != 1) return nullptr;
        lastValue = value;
        dirty = false;
    }
    return rendered;
}

bool SavePending() { return superSave || quickSave || *pending != 0; }

bool InitialSave(CCINIClass& settings, bool& handled)
{
    if (handled || Session.Type != GAME_NORMAL || !Scen || !MaySave()) return false;
    handled = true;
    return B2::Save(B2::MapPlan(),0,nullptr,&settings,B2::ReadBool,[&] {
        return settings.Get_Bool("Phobos","SaveGameOnScenarioStart",true);
    });
}

bool RequestQuickSave()
{
    if (!Scen || !MaySave()) return false;
    quickGeneration = YR::Common::Scenario().generation;
    quickSave = true;
    return true;
}
void CancelSuperSave() { superSave = false; }
bool RequestSuperSave()
{
    if (!Scen || !RulesActive() || !MaySave()) return false;
    superSave = true;
    return true;
}

bool TakeSave(wchar_t (&label)[128])
{
    if (superSave) {
        superSave = false;
        if (Scen && RulesActive() && MaySave()) {
            const auto* title = Session.Type == GAME_NORMAL ? Scen->UINameLoaded : Scen->Description;
            return swprintf_s(label,L"%.116ls - SaveGame",title) > 0;
        }
    }
    if (quickSave) {
        quickSave = false;
        if (quickGeneration == YR::Common::Scenario().generation && Scen && MaySave()) {
            const auto* suffix = StringTable::LoadString("TXT_QUICKSAVE_SUFFIX",nullptr,__FILE__,__LINE__);
            if (!suffix || !*suffix || !wcsncmp(suffix,L"MISSING:",8)) suffix = L"Quicksaved";
            const auto* title = Session.Type == GAME_NORMAL ? Scen->UINameLoaded : Scen->Description;
            return swprintf_s(label,L"%.80ls - %.44ls",title,suffix)>0;
        }
    }
    if (!*pending) return false;
    const auto* api = LabelApi();
    const bool local=nativeLabel;
    const bool allowed = pendingGeneration==YR::Common::Scenario().generation &&
        MapRules::Active() && MaySave() && (local ? B2::MapPlan()!=nullptr : api!=nullptr);
    char key[sizeof(pending)];
    strcpy_s(key,pending);
    pending[0] = 0;
    const auto* suffix = allowed ? StringTable::LoadString(key,nullptr,__FILE__,__LINE__) : nullptr;
    if (!suffix || !*suffix || !wcsncmp(suffix,L"MISSING:",8)) return false;
    const auto* title = Session.Type == GAME_NORMAL ? Scen->UINameLoaded : Scen->Description;
    if (local) return swprintf_s(label,L"%.80ls - %.44ls",title,suffix)>0;
    return api->label(title,suffix,label,128) == 1;
}
}
