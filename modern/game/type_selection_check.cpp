// SPDX-License-Identifier: GPL-3.0-or-later
// Run with check_type_selection.ps1 after building the x64 game.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rules.h"
#include "_map.h"
#include "globals.h"
#include "ccfile.h"
#include "ccini.h"
#include "event.h"
#include "queue.h"
#include "planning.h"
#include "keyboard.h"
#include "command.h"
#include "index.h"
#include "_command.h"
#include "mainloop.h"
#include "game/type_select.h"
#include "game/hotkey_settings.h"
#include "game/hotkey_dialog.h"
#include "game/hotkey_editor.h"
#include <vector>
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "tactical.h"
#include "techno.h"
#include "unittype.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <array>
#include <filesystem>
#include <fstream>

void Init_Commands();
bool Init_Hotkeys();
bool __fastcall Command_Allows_Key(int key);

using NameList = DynamicVectorClass<char const *>;
NameList * FUN_00732D10();
void __fastcall FUN_00732950();
void __fastcall FUN_00732280(bool clear);
bool IsTypeSelecting();
extern KeyboardClass* Keyboard;
extern bool UserInputLocked;
void __fastcall Modern_Type_Select_Visible(TechnoClass * primary,char const * name,char const * deploys_into,char const * undeploys_into);
extern bool DAT_00B0FE64;
extern bool AllowVoice;
extern QueueClass<EventClass, MAX_EVENTS * 2> MirrorList;
bool __fastcall Planning_Can_Add();
void __fastcall Planning_Remove_Node(PlanningNodeClass*);
int __fastcall Planning_Count(int);
void __fastcall Planning_Update();
extern bool DAT_00AC4CB0;
extern int DAT_00AC4C90;
int __fastcall Add_Compressed_Events(void*, int, int, int, int, int*);
int __fastcall Extract_Compressed_Events(void*, int);
bool __fastcall Planning_Add_Order(TechnoClass*, EventClass*);
int __fastcall Planning_Event_Result(PlanningTokenClass*, EventClass const&);

namespace {

struct SelectionUnit final : TechnoClass {
    SelectionUnit(UnitTypeClass const &type, HouseClass &owner) : TechnoClass(&owner), type_(&type)
    {
        House = &owner;
        IsInLimbo = false;
        IsActive = true;
    }
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID *) override { return E_NOTIMPL; }
    RTTIType Fetch_RTTI() const override { return RTTI_UNIT; }
    int Fetch_Object_Size() const override { return sizeof(*this); }
    ObjectTypeClass const * Class_Of() const override { return type_; }
    void Death_Announcement(TechnoClass const *) const override {}
    bool ForceCreate(Coord &, unsigned) override { return false; }

    UnitTypeClass const *type_;
};

void Require(bool condition, char const *message)
{
    if (condition) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(EXIT_FAILURE);
}

bool Select_Type()
{
    __try {
        FUN_00732950();
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        std::fputs("FAIL: the production type-selection command accessed an invalid address\n", stderr);
        return false;
    }
}

namespace fs=std::filesystem;
struct SettingsDirectory {
    fs::path previous=fs::current_path();
    fs::path parent=fs::absolute(fs::temp_directory_path()).lexically_normal();
    fs::path path=parent/(L"YRHotkey-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    SettingsDirectory() {
        if (parent!=parent.root_path() && parent.filename().empty()) parent=parent.parent_path();
        Require(path.is_absolute() && path.parent_path()==parent,"verify the absolute owned settings directory");
        Require(fs::create_directory(path),"create an owned isolated settings directory");
        fs::current_path(path);
    }
    ~SettingsDirectory() {
        fs::current_path(previous);
        if (path.is_absolute() && path.parent_path()==parent && path.filename().wstring().starts_with(L"YRHotkey-")) fs::remove_all(path);
    }
};

void Check_Numeric_Groups(KeyboardClass& keyboard,SelectionUnit& first,SelectionUnit& second,
                          SelectionUnit& other,SelectionUnit& hostile)
{
    Require(!CurrentObject.Count() && AllCommands.Count()==0,"empty selection and catalog before numeric groups");
    SettingsDirectory directory;
    {
        std::ofstream file("KEYBOARDMD.INI");
        file << "[Hotkey]\n";
        for (int n=1;n<=10;++n) {
            const int key=KN_0+n%10;
            file << "TeamCreate_" << n << '=' << (key|KN_CTRL_BIT) << '\n'
                 << "TeamSelect_" << n << '=' << key << '\n'
                 << "TeamAddSelect_" << n << '=' << (key|KN_SHIFT_BIT) << '\n'
                 << "TeamCenter_" << n << '=' << (key|KN_ALT_BIT) << '\n';
        }
        file << "Taunt_1=116\nTaunt_8=123\nDelete=110\n";
    }
    auto* previous=Keyboard;
    Keyboard=&keyboard;
    const bool voice=AllowVoice;
    YR::Input::Bindings<CommandClass> saved;
    saved.Swap(HotkeyCommands);
    Init_Commands();
    Require(HotkeyCommands[KN_DELETE] && !strcmp(HotkeyCommands[KN_DELETE]->Get_Unique_Name(),"Delete"),
        "legacy decimal binding resolves to the planning Delete key");
    auto press=[](int value) {
        KeyNumType down=KeyNumType(value);
        Keyboard_Process(down);
        KeyNumType up=KeyNumType(value|KN_RLSE_BIT);
        Keyboard_Process(up);
    };
    // The five groups of stock commands format names in one shared buffer.
    // A subsequent name lookup must not invalidate any previously loaded key.
    for (int n=1;n<=10;++n) {
        const int key=KN_0+n%10;
        const auto bound=[&](int modifiers,const char* prefix) {
            const auto* command=HotkeyCommands[key|modifiers];
            return command && std::string(prefix)+std::to_string(n)==command->Get_Unique_Name();
        };
        Require(bound(KN_CTRL_BIT,"TeamCreate_") && bound(0,"TeamSelect_") &&
            bound(KN_SHIFT_BIT,"TeamAddSelect_") && bound(KN_ALT_BIT,"TeamCenter_"),
            "all numeric team bindings survive registration of later teams and taunts");
    }
    Require(HotkeyCommands[116] && !std::strcmp(HotkeyCommands[116]->Get_Unique_Name(),"Taunt_1"),
        "numbered taunts also keep their own bindings");
    const auto* one=HotkeyCommands[KN_CTRL_BIT|KN_1];
    const auto* two=HotkeyCommands[KN_CTRL_BIT|KN_2];
    YR::Input::Bindings<CommandClass> duplicate;
    duplicate.Replace({{KN_J,two},{KN_J,one}});
    Require(duplicate[KN_J]==one,"shared numbered commands are ordered by the original names");
    duplicate.Remove_Command(one);
    duplicate.Add_Index(KN_J,one);
    Require(duplicate[KN_J]==one,"editing a shared key preserves numeric command order");
    const int enemyGroup=hostile.Group;
    hostile.Group=0;
    Require(first.Select() && second.Select(),"select two units for team 1");
    press(KN_CTRL_BIT|KN_1);
    Require(first.Group==0 && second.Group==0 && other.Group!=0 && hostile.Group==0,
        "Ctrl+1 writes only the local selection to team 1");
    first.Unselect();
    second.Unselect();
    Require(other.Select(),"select a different unit before recalling the team");
    press(KN_1);
    Require(first.IsSelected && second.IsSelected && !other.IsSelected && !hostile.IsSelected &&
        CurrentObject.Count()==2,"1 recalls both team members and replaces the previous selection");
    first.Unselect();
    press(KN_CTRL_BIT|KN_1);
    Require(first.Group==-1 && second.Group==0 && hostile.Group==0,"reassignment releases old local members only");
    second.Unselect();
    Require(other.Select(),"prepare additive recall");
    press(KN_SHIFT_BIT|KN_1);
    Require(other.IsSelected && second.IsSelected && !first.IsSelected && !hostile.IsSelected,
        "Shift+1 adds the reassigned group");
    press(KN_CTRL_BIT|KN_0);
    Require(second.Group==9 && other.Group==9,"Ctrl+0 assigns the tenth group");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    press(KN_0);
    Require(second.IsSelected && other.IsSelected && CurrentObject.Count()==2,"0 recalls the tenth group");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    second.Group=other.Group=-1;
    hostile.Group=enemyGroup;
    AllowVoice=voice;
    Keyboard=previous;
    YR::Input::Clear_Hotkey_State();
    for (int i=0;i<AllCommands.Count();++i) delete AllCommands[i];
    AllCommands.Clear();
    saved.Swap(HotkeyCommands);
    std::puts("PASS: numeric group INI registration, Ctrl+1, 1, reassignment, Shift+1 and Ctrl+0");
}

void Check_Shared_Hotkeys(KeyboardClass& keyboard,ScenarioClass& scenario)
{
    std::array<unsigned char,sizeof(scenario.RandomNumber)> random{};
    std::memcpy(random.data(),&scenario.RandomNumber,random.size());
    YR::Input::Bindings<CommandClass> saved;
    saved.Swap(HotkeyCommands);
    std::array<int,32> log{};
    unsigned count=0;
    struct Binding final : CommandClass {
        const char* name;
        int id;
        std::array<int,32>& log;
        unsigned& count;
        bool clear=false,repeat=false,protect=false;
        KeyNumType* mutate=nullptr;
        mutable int lastInput=0;
        Binding(const char* label,int value,std::array<int,32>& output,unsigned& size) : name(label),id(value),log(output),count(size) {}
        const char* Get_Unique_Name() const override { return name; }
        const wchar_t* Get_Category() const override { return L"Control"; }
        const wchar_t* Get_Description() const override { return L""; }
        bool ExtraTriggerCondition(int) const override { return true; }
        bool PreventCombinationOverride(int) const override { return protect; }
        bool Unknown1C(int key) const override { return repeat && !(key & KN_RLSE_BIT); }
        void Execute(int key) const override {
            Require(count<log.size(),"bounded shared hotkey trace");
            log[count++]=id+((key & KN_RLSE_BIT) ? 100 : 0);
            lastInput=key;
            if (mutate) *mutate=KN_K;
            if (clear) HotkeyCommands.Clear();
        }
    } alpha("HOTKEY_ALPHA",1,log,count),beta("HOTKEY_BETA",2,log,count);
    HotkeyCommands.Add_Index(KN_J,&beta);
    HotkeyCommands.Add_Index(KN_J,&alpha);
    KeyNumType input=KN_J;
    Keyboard_Process(input);
    Require(count==2 && log[0]==1 && log[1]==2,"production dispatch fans out in unique-name order");
    input=KeyNumType(KN_J|KN_RLSE_BIT);
    Keyboard_Process(input);
    Require(count==4 && log[2]==101 && log[3]==102,"release reaches every shared binding");
    count=0;
    alpha.clear=true;
    alpha.mutate=&input;
    input=KN_J;
    Keyboard_Process(input);
    Require(count==2 && log[0]==1 && log[1]==2 && !HotkeyCommands.Count(),"nested binding changes retain the in-flight command snapshot");
    Require(input==KN_K && beta.lastInput==KN_J,"every shared command receives the original event despite a nested input change");
    alpha.clear=false;
    alpha.mutate=nullptr;
    HotkeyCommands.Add_Index(KN_J,&beta);
    HotkeyCommands.Add_Index(KN_J,&alpha);
    count=0;
    alpha.repeat=true;
    Require(keyboard.Put(KN_J) && keyboard.Put(KN_J) && keyboard.Put(KN_J),"queue repeated shared hotkey input");
    input=KN_J;
    Keyboard_Process(input);
    Require(count==2 && !keyboard.Has_Queued_Input(),"repeat suppression runs after every shared command executed once");
    alpha.repeat=false;
    const bool savedLock=UserInputLocked;
    UserInputLocked=true;
    count=0;
    input=KN_J;
    Keyboard_Process(input);
    UserInputLocked=savedLock;
    Require(!count,"input lock blocks the entire non-debug group");
    beta.protect=true;
    input=KeyNumType(KN_J|KN_CTRL_BIT);
    Keyboard_Process(input);
    Require(count==1 && log[0]==2 && !Command_Allows_Key(KN_J|KN_CTRL_BIT),"modifier protection considers every member rather than a representative owner");
    HotkeyCommands.Clear();
    Require(AllCommands.Count()==0,"isolated fixture owns the command catalog");
    {
        SettingsDirectory directory;
        std::puts("PASS: isolated hotkey configuration directory");
        { std::ofstream file("KEYBOARDMD.INI"); file<<"[Hotkey]\nUNKNOWN_EXTENSION=314\n[Unrelated]\nKeep=42\n"; }
        AllCommands.Add(&alpha);
        AllCommands.Add(&beta);
        alpha.protect=false;
        beta.protect=false;
        YR::Input::HotkeyDraft<CommandClass> draft;
        for (const auto* command : {&alpha,&beta}) {
            YR::Input::HotkeyDraft<CommandClass>::Row row;
            row.command=command; row.key=row.saved=KN_J; row.label=L"J";
            draft.rows.push_back(std::move(row));
        }
        draft.Rebuild();
        Require(YR::Input::Save_Hotkey_Config(draft),"save shared bindings through production INI code");
        std::puts("PASS: production hotkey configuration saved");
        Require(Init_Hotkeys(),"reload shared bindings through production INI code");
        Require(HotkeyCommands.At(KN_J) && HotkeyCommands.At(KN_J)->size()==2,"config reload retains every command sharing a key");
        draft.Set_Key(0,0,L"Unbound");
        Require(YR::Input::Save_Hotkey_Config(draft) && Init_Hotkeys(),"save and reload an explicit zero binding");
        Require(!HotkeyCommands.Key(&alpha) && HotkeyCommands.Key(&beta)==KN_J && YR::Input::Was_Hotkey_Configured(&alpha),"zero remains explicit without removing a shared peer");
        {
            CCINIClass ini;
            CCFileClass file("KEYBOARDMD.INI");
            Require(ini.Load(file,false) && ini.Get_Int("Hotkey","UNKNOWN_EXTENSION",0)==314 &&
                ini.Get_Int("Unrelated","Keep",0)==42,"saving preserves unknown commands and unrelated sections");
        }
        std::ifstream beforeFile("KEYBOARDMD.INI",std::ios::binary);
        const std::string before((std::istreambuf_iterator<char>(beforeFile)),{});
        beforeFile.close();
        draft.Set_Key(1,KN_K,L"K");
        Require(SetFileAttributesW(L"KEYBOARDMD.INI",FILE_ATTRIBUTE_READONLY)!=0,"make only the owned test configuration read-only");
        Require(!YR::Input::Save_Hotkey_Config(draft),"atomic replacement failure is reported without publication");
        Require(SetFileAttributesW(L"KEYBOARDMD.INI",FILE_ATTRIBUTE_NORMAL)!=0,"restore the owned test file attributes");
        std::ifstream afterFile("KEYBOARDMD.INI",std::ios::binary);
        const std::string after((std::istreambuf_iterator<char>(afterFile)),{});
        Require(before==after && HotkeyCommands.Key(&beta)==KN_J && draft.rows[1].key==KN_K && draft.changed==2,
            "failed save preserves the original file, live bindings and unsaved draft");
        AllCommands.Clear();
        HotkeyCommands.Clear();
    }
    std::puts("PASS: production hotkey INI sharing, explicit zeros, unknown entries and failed-save rollback");
    YR::Input::Register_Hotkey_Commands();
    const auto* held=YR::Input::Attack_Move_Modifier();
    Require(held && !std::strcmp(held->Get_Unique_Name(),"AttackMoveModifier") &&
        YR::Input::Default_Hotkey(held)==(WWKEY_CTRL_BIT|WWKEY_SHIFT_BIT),"held attack move exposes a configurable default chord");
    HotkeyCommands.Add_Index(KN_A,held);
    Require(HotkeyCommands.Key(held)==KN_A,"held attack move can use an ordinary key");
    HotkeyCommands.Remove_Command(held);
    const bool savedFocus=GameInFocus;
    GameInFocus=true;
    Require(!YR::Input::Attack_Move_Held(),"explicitly unbound attack move has no legacy modifier fallback");
    GameInFocus=savedFocus;
    YR::Input::Clear_Hotkey_State();
    for (int i=0;i<AllCommands.Count();++i) delete AllCommands[i];
    AllCommands.Clear();
    saved.Swap(HotkeyCommands);
    Require(!std::memcmp(random.data(),&scenario.RandomNumber,random.size()),"hotkey configuration and shared input preserve simulation RNG");
    std::puts("PASS: production shared-key ordering, release, snapshot, repeats, locks, modifiers and attack-move configuration");
}

} // namespace

int main()
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    RulesClass rules;
    Rule = &rules;
    ScenarioClass scenario;
    Scen = &scenario;
    Session.Type = GAME_NORMAL;
    AllowVoice = false;

    HouseTypeClass playerType("SELECT_PLAYER"), enemyType("SELECT_ENEMY");
    HouseClass player(&playerType), enemy(&enemyType);
    PlayerPtr = &player;
    player.IsPlayerControl = true;
    enemy.IsPlayerControl = false;

    UnitTypeClass same("TYPE_TEST_A"), different("TYPE_TEST_B");
    same.IsSelectable = different.IsSelectable = true;
    same.IsSelectableCombatant = different.IsSelectableCombatant = true;
    Tactical tactical;
    SelectionUnit seed(same, player), visible(same, player), offscreen(same, player);
    SelectionUnit other(different, player), hostile(same, enemy), disabled(same, player);
    disabled.Deactivated = true;
    Require(tactical.Add_To_Selectables(&seed, Point2D(10, 10))
            && tactical.Add_To_Selectables(&visible, Point2D(40, 10))
            && tactical.Add_To_Selectables(&other, Point2D(70, 10))
            && tactical.Add_To_Selectables(&hostile, Point2D(100, 10))
            && tactical.Add_To_Selectables(&disabled, Point2D(130, 10)), "register the visible units");
    EventClass placeholder;
    placeholder.ID = -1;
    placeholder.IsExecuted = false;
    placeholder.Execute();
    placeholder.Type = EventClass::LAST_EVENT;
    placeholder.Execute();
    Require(!placeholder.IsExecuted && !CurrentObject.Count(), "empty and unknown commands ignore invalid senders");
    Require(seed.Select(), "select the seed through the game selection API");
    {
        const std::unique_ptr<NameList> names(FUN_00732D10());
        Require(reinterpret_cast<std::uintptr_t>(names.get()) > UINT32_MAX,
                "the game builds the name list above the 32-bit address boundary");
        Require(names->Count() == 1 && std::strcmp((*names)[0], "TYPE_TEST_A") == 0, "collect the seed's name");
    }
    std::puts("PASS: the production name list is allocated above 4 GiB");

    DAT_00B0FE64 = true;
    if (!Select_Type()) return EXIT_FAILURE;
    Require(seed.IsSelected && visible.IsSelected && !offscreen.IsSelected && !DAT_00B0FE64
              && CurrentObject.Count() == 2, "first selection resets the scope and adds only a visible match");
    Require(!other.IsSelected && !hostile.IsSelected && !disabled.IsSelected, "reject unrelated or unavailable objects");

    using YR::Input::ProcessTypeSelect;
    auto& hold = YR::Input::typeSelect;
    KeyboardClass keyboard;
    auto* savedKeyboard = Keyboard;
    Keyboard = &keyboard;
    struct TestBinding final : CommandClass {
        char const* Get_Unique_Name() const override { return "TypeSelect"; }
        wchar_t const* Get_Category() const override { return L"Selection"; }
        wchar_t const* Get_Description() const override { return L""; }
        bool ExtraTriggerCondition(int) const override { return true; }
        void Execute(int key) const override { YR::Input::ProcessTypeSelect(key); }
    } binding;
    HotkeyCommands.Add_Index(KN_X, &binding);
    KeyNumType press = KN_X;
    Keyboard_Process(press);
    Require(IsTypeSelecting(), "custom binding starts type selection");
    KeyNumType otherRelease = KeyNumType(KN_T | KN_RLSE_BIT);
    Keyboard_Process(otherRelease);
    Require(IsTypeSelecting(), "unrelated release leaves custom binding held");
    KeyNumType modified = KeyNumType(KN_X | KN_CTRL_BIT | KN_RLSE_BIT);
    Keyboard_Process(modified);
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "unmatched Ctrl release cancels without a tap");
    ProcessTypeSelect(KN_X);
    modified = KeyNumType(KN_X | KN_ALT_BIT | KN_RLSE_BIT);
    Keyboard_Process(modified);
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "unmatched Alt release cancels without a tap");
    ProcessTypeSelect(KN_X);
    const bool savedLock = UserInputLocked;
    UserInputLocked = true;
    KeyNumType lockedRelease = KeyNumType(KN_X | KN_RLSE_BIT);
    Keyboard_Process(lockedRelease);
    UserInputLocked = savedLock;
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "locked release cancels without a tap");
    ProcessTypeSelect(KN_T);
    hold.Sample(false, false);
    hold.Sample(false, false);
    Require(IsTypeSelecting(), "allow two idle samples for a delayed release");
    hold.Sample(false, true);
    hold.Sample(false, false);
    hold.Sample(false, false);
    Require(IsTypeSelecting(), "held key restarts the recovery interval");
    hold.Sample(false, false);
    ProcessTypeSelect(KN_T | KN_RLSE_BIT);
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "late release after recovery cannot trigger a selection");
    hold.Press(KN_T, 100);
    hold.Press(KN_T, 599);
    Require(!hold.Release(KN_T, 601) && !IsTypeSelecting(), "key repeat cannot turn a hold into a tap");
    hold.Press(KN_X, UINT32_MAX - 249);
    Require(hold.Release(KN_X, 250), "inclusive 500 ms tap survives timer rollover");
    ProcessTypeSelect(KN_X);
    keyboard.Clear();
    Require(!IsTypeSelecting(), "clearing the active keyboard disarms type selection");
    press = KN_X;
    Keyboard_Process(press);
    Require(keyboard.Put(KN_X | KN_RLSE_BIT), "queue normal release");
    for (int i = 0; i < 5; ++i) hold.Sample(keyboard.Has_Queued_Input(), false);
    Require(IsTypeSelecting() && keyboard.Has_Queued_Input(), "queued release stays available for the tap");
    auto normalRelease = keyboard.Get();
    struct RedrawProbe : MapClass {
        static unsigned char Count() { return Map.*(&RedrawProbe::Redraws); }
    };
    const auto redraws = RedrawProbe::Count();
    Keyboard_Process(normalRelease);
    Require(RedrawProbe::Count() == redraws, "type selection does not request full tactical redraws");
    HotkeyCommands.Remove_Index(KN_X);
    Check_Shared_Hotkeys(keyboard,scenario);
    Keyboard = savedKeyboard;
    Require(!IsTypeSelecting(), "normal release exits type selection");
    std::puts("PASS: type-select tap, repeat, remapping, modifiers, queue and lost key-up recovery");
    Require(offscreen.IsSelected && DAT_00B0FE64 && CurrentObject.Count() == 3,
            "the same-type hotkey expands to the map after exhausting visible matches");
    Require(!other.IsSelected && !hostile.IsSelected && !disabled.IsSelected, "map expansion still filters candidates");
    if (!Select_Type()) return EXIT_FAILURE;
    Require(DAT_00B0FE64 && CurrentObject.Count() == 3, "another press keeps the same expanded selection");

    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    Require(seed.Select(), "reset to the seed");
    FUN_00732280(false);
    Require(seed.IsSelected && visible.IsSelected && other.IsSelected && !offscreen.IsSelected
              && !DAT_00B0FE64, "combatant selection still accepts its scalar predicate context");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    Require(seed.Select() && visible.Select(), "select the visible matches");
    DAT_00B0FE64 = false;
    Modern_Type_Select_Visible(&seed, "TYPE_TEST_A", nullptr, nullptr);
    Require(seed.IsSelected && visible.IsSelected && !offscreen.IsSelected
              && !other.IsSelected && !hostile.IsSelected && !disabled.IsSelected
              && !DAT_00B0FE64 && CurrentObject.Count() == 2,
            "visible-only type selection keeps the same-screen scope after every visible match is selected");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    Require(other.Select(), "select a different type");
    Modern_Type_Select_Visible(&seed, "TYPE_TEST_A", nullptr, nullptr);
    Require(other.IsSelected && seed.IsSelected && visible.IsSelected && !offscreen.IsSelected
              && CurrentObject.Count() == 3,
            "the double-click type selection adds without clearing the current selection");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    {
        std::vector<std::unique_ptr<SelectionUnit>> group;
        for (int i = 0; i < 1100; ++i) {
            group.push_back(std::make_unique<SelectionUnit>(same, player));
            Require(tactical.Add_To_Selectables(group.back().get(), {10, 21}), "register dense unit group");
        }
        tactical.Select_These(Rect(8, 20, 6, 4), nullptr);
        Require(CurrentObject.Count() == 1100, "rubber band selects the entire group beyond 500 and 1024");
        PlanningNodeClass::PlanningModeActive = true;
        Require(Planning_Can_Add(), "more than 128 planners");
        PlanningNodeClass::PlanningModeActive = false;
        while (CurrentObject.Count()) CurrentObject[CurrentObject.Count() - 1]->Unselect();
    }

    Check_Numeric_Groups(keyboard,seed,visible,other,hostile);

    // Exercise both event rings across wrap, growth and reset.
    auto burst = [](auto& queue) {
        queue.Init();
        EventClass e;
        for (unsigned i = 0; i < 1200; ++i) {
            e.Frame = i;
            Require(queue.Add(e, i + 100), "enqueue entire group");
            if (i < 37) queue.Next();
        }
        e.Frame = 36;
        Require(queue.Add_Head(e) && queue.First().Frame == 36, "insert before wrapped batch");
        queue.Next();
        for (unsigned i = 37; i < 1200; ++i) {
            Require(queue.Count && queue.First().Frame == i && queue.Timing(0) == i + 100, "preserve order and timing");
            queue.Next();
        }
        queue.Init();
        Require(!queue.Count && queue.Add(e) && queue.Next() == 0, "queue reset");
    };
    burst(OutList);
    burst(MirrorList);

    // A compressed run only sends Whom for subsequent orders. Check both ends.
    Session.FrameSendRate = 1;
    auto roundTrip = [](char planning, bool follow, bool same, bool differentLeader = false, bool cached = false) {
        OutList.Init();
        DoList.Init();
        EventClass first;
        first.Type = EventClass::MEGAMISSION;
        first.Data.MegaMission = {};
        first.Data.MegaMission.Whom = {101, RTTI_UNIT};
        first.Data.MegaMission.Mission = MISSION_MOVE;
        first.Data.MegaMission.Slot = -1; // sender owns this byte
        EventClass second = first;
        second.Data.MegaMission.Whom = {102, RTTI_UNIT};
        second.Data.MegaMission.IsPlanningEvent = planning;
        if (follow) second.Data.MegaMission.Follow = {103, RTTI_UNIT};
        if (differentLeader) first.Data.MegaMission.Follow = {104, RTTI_UNIT};
        if (planning == 6) {
            // The list cache keys on Whom alone, independently of planning and ownership.
            first.Data.MegaMission.Whom = {201, RTTI_UNIT};
            second.Data.MegaMission.Whom = {202, RTTI_UNIT};
            first.Data.MegaMission.IsPlanningEvent = 6;
            first.Data.MegaMission.Mission = second.Data.MegaMission.Mission = MISSION_GUARD;
            first.Data.MegaMission.Follow = {104, RTTI_NONE};
            second.Data.MegaMission.Follow = {103, RTTI_NONE};
        }
        if (same) {
            first.Data.MegaMission.IsPlanningEvent = planning;
            first.Data.MegaMission.Follow = second.Data.MegaMission.Follow;
        }
        Require(OutList.Add(first) && OutList.Add(second), "enqueue pair of orders");
        unsigned char packet[256] = {};
        EventClass header;
        header.Type = EventClass::FRAMESYNC;
        header.ID = 0;
        header.Frame = 1;
        header.Data.FrameInfo = {};
        constexpr int prefix = offsetof(EventClass, Data) + sizeof(header.Data.FrameInfo);
        std::memcpy(packet, &header, prefix);
        int added = 0;
        int size = Add_Compressed_Events(packet, sizeof(packet), 1, prefix, 2, &added);
        Require(added == 2 && DoList.Count == 2 && packet[prefix + 1] == (cached ? 0 : same ? 2 : 1),
                "only merge orders with matching planning and follow state");
        DoList.Init();
        Require(Extract_Compressed_Events(packet, size) == 2, "decode both orders with valid cache slots");
        Require(DoList[0].Data.MegaMission.IsPlanningEvent == first.Data.MegaMission.IsPlanningEvent &&
                DoList[1].Data.MegaMission.IsPlanningEvent == planning &&
                DoList[0].Data.MegaMission.Follow == first.Data.MegaMission.Follow &&
                DoList[1].Data.MegaMission.Follow == second.Data.MegaMission.Follow &&
                DoList[0].Data.MegaMission.Whom == first.Data.MegaMission.Whom &&
                DoList[1].Data.MegaMission.Whom == second.Data.MegaMission.Whom, "preserve order state on peer");
        if (planning == 6)
            Require(DoList[0].Data.MegaMission.Follow.ID == (same ? 103 : 104) &&
                    DoList[1].Data.MegaMission.Follow.ID == 103, "preserve original owners of shared orders");
        DoList.Init();
    };
    roundTrip(1, false, false);
    roundTrip(2, false, false);
    roundTrip(0, true, false);
    roundTrip(0, true, false, true);
    roundTrip(1, true, true);
    roundTrip(6, false, false);
    roundTrip(6, false, true);
    roundTrip(6, false, true, false, true);

    EventClass move;
    move.Type = EventClass::MEGAMISSION;
    move.ID = enemy.HeapID;
    move.Data.MegaMission.Mission = MISSION_MOVE;
    TargetTracker.Add_Index(visible.Fetch_ID(), &visible);
    move.Data.MegaMission.Target = TargetClass(&visible);
    auto& active = PlanningTokenClass::Technos;
    auto checkRoutes = [&](int count) {
        Require(active.Count() == count && Planning_Count(enemy.HeapID) == count,
            "active route owners and house count agree after editing");
    };
    checkRoutes(0);
    move.Frame = 80;
    Require(Planning_Add_Order(&hostile, &move), "start a one-waypoint route");
    checkRoutes(1);
    hostile.PlanningToken->Remove_Node_At(-1);
    hostile.PlanningToken->Remove_Node_At(1);
    Require(hostile.PlanningToken->Node_Count() == 1, "ignore stale waypoint indices");
    Planning_Remove_Node(hostile.PlanningToken->Node_At(0));
    checkRoutes(0);
    Require(Planning_Add_Order(&hostile, &move), "reuse emptied route");
    move.Frame++;
    Require(Planning_Add_Order(&hostile, &move), "append waypoint");
    hostile.PlanningToken->Remove_Node_At(1);
    checkRoutes(1);
    TargetTracker.Remove_Index(visible.Fetch_ID());
    DAT_00AC4CB0 = true; // Suppress cursor hover in this headless run.
    DAT_00AC4C90 = -1;
    Planning_Update();
    DAT_00AC4CB0 = false;
    Require(!hostile.PlanningToken->Node_Count(), "remove order for vanished target");
    checkRoutes(0);
    delete hostile.PlanningToken;
    checkRoutes(0);
    TargetTracker.Add_Index(visible.Fetch_ID(), &visible);
    SelectionUnit partner(same, enemy);
    move.Frame++;
    Require(Planning_Add_Order(&hostile, &move) && Planning_Add_Order(&partner, &move),
        "share a waypoint across two routes");
    auto* shared = hostile.PlanningToken->Node_At(0);
    Require(shared == partner.PlanningToken->Node_At(0), "waypoint is shared");
    checkRoutes(2);
    Planning_Remove_Node(shared);
    checkRoutes(0);
    delete hostile.PlanningToken;
    delete partner.PlanningToken;
    std::puts("PASS: manual, shared and invalidated final waypoints retire route owners");

    for (unsigned i = 0; i < 64; ++i) {
        move.Frame = 100 + i;
        if (i == 15) Require(Planning_Event_Result(seed.PlanningToken, move) == -1, "no early node warning");
        Require(Planning_Add_Order(&seed, &move), "record order after sixteenth waypoint");
    }
    Require(seed.PlanningToken && seed.PlanningToken->Node_Count() == 64 &&
        seed.PlanningToken->Event_At(63).Frame == 163, "retain the tail of a long plan");
    delete seed.PlanningToken;
    TargetTracker.Remove_Index(visible.Fetch_ID());
    Require(!seed.PlanningToken, "release long plan");
    PlayerPtr = nullptr;
    std::puts("PASS: production type selection stays local, expands on repeat, adds without clearing, and leaves combatant selection working");
}
