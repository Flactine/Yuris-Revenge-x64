// SPDX-License-Identifier: GPL-3.0-or-later
// Run with check_type_selection.ps1 after building the x64 game.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rules.h"
#include "globals.h"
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

using NameList = DynamicVectorClass<char const *>;
NameList * FUN_00732D10();
void __fastcall FUN_00732950();
void __fastcall FUN_00732280(bool clear);
void Type_Select_Key_Down();
void Type_Select_Key_Up();
void __fastcall Modern_Type_Select_Visible(char const * name, char const * deploys_into, char const * undeploys_into);
extern bool DAT_00B0FE64;
extern bool AllowVoice;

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

} // namespace

int main()
{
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

    Type_Select_Key_Down();
    Type_Select_Key_Up();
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
    Modern_Type_Select_Visible("TYPE_TEST_A", nullptr, nullptr);
    Require(seed.IsSelected && visible.IsSelected && !offscreen.IsSelected
              && !other.IsSelected && !hostile.IsSelected && !disabled.IsSelected
              && !DAT_00B0FE64 && CurrentObject.Count() == 2,
            "visible-only type selection keeps the same-screen scope after every visible match is selected");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    Require(other.Select(), "select a different type");
    Modern_Type_Select_Visible("TYPE_TEST_A", nullptr, nullptr);
    Require(other.IsSelected && seed.IsSelected && visible.IsSelected && !offscreen.IsSelected
              && CurrentObject.Count() == 3,
            "the double-click type selection adds without clearing the current selection");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    PlayerPtr = nullptr;
    std::puts("PASS: production type selection stays local, expands on repeat, adds without clearing, and leaves combatant selection working");
}
