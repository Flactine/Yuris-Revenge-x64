// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "mission_actions.h"
#include "rules_session.h"
#include "mission_api.h"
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
const PhobosMissionV1* Api()
{
    const auto* api = Lookup<PhobosMissionV1>(PH_MISSION_SERVICE,1);
    return api && api->semantics == 1 && api->configure && api->format && api->label ? api : nullptr;
}

PH_MissionTimer timer{};
bool configured{}, dirty{};
wchar_t rendered[48]{};
int lastValue{};
char pending[32]{};
bool superSave{};
// Borrow only within one configured session. MapRules clears this binding
// before releasing its fixed variable slots. The DLL only sees scalar values.
const int32_t* watched{};

void BindTimer()
{
    watched = timer.mode >= 3 ? MapRules::TimerVariable(timer.mode == 4,timer.base) : nullptr;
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
    superSave = false;
    timer = {};
    configured = dirty = false;
    watched = nullptr;
    pending[0] = 0;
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
    if (!MapRules::Active() || !Available()) return;
    if (entry.Action == 500) {
        if (MaySave() && *entry.Text && strnlen(entry.Text,sizeof(pending)) < sizeof(pending))
            strcpy_s(pending,entry.Text);
    } else if (entry.Action == 513) {
        const auto& args = entry.TriggerRect;
        if (Api()->configure(&timer,args.X,args.Y,args.Width) == 1) BindTimer();
    }
}

const wchar_t* TimerText(int seconds)
{
    if (!configured || !MapRules::Active()) return nullptr;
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

bool SavePending() { return superSave || *pending != 0; }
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
    if (!*pending) return false;
    const auto* api = Api();
    const bool allowed = api && MapRules::Active() && MaySave();
    const auto* suffix = allowed ? StringTable::LoadString(pending,nullptr,__FILE__,__LINE__) : nullptr;
    pending[0] = 0;
    if (!suffix || !*suffix || !wcsncmp(suffix,L"MISSING:",8)) return false;
    const auto* title = Session.Type == GAME_NORMAL ? Scen->UINameLoaded : Scen->Description;
    return api->label(title,suffix,label,128) == 1;
}
}
