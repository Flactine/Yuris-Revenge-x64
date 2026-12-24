// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/upgrade_work.h"
#include "game/extensions/upgrade_policy.h"
#include "game/production_index.h"
#include "ccini.h"
namespace {
struct FactoryOverlayOptions {
    const char* enabled;
    const char* visibility;
    const char* pips;
    const char* offset;
    const char* shape;
};
int32_t __cdecl FactoryOverlayRead(void* context, uint32_t source, const char* section, const char* key,
    char* dest, uint32_t size)
{
    const auto& opts = *static_cast<FactoryOverlayOptions*>(context);
    const char* value = "";
    if (source == YR_INI_RULES && !strcmp(section,"AudioVisual")) {
        if (!strcmp(key,"FactoryProgressDisplay")) value = opts.enabled;
        else if (!strcmp(key,"FactoryProgressDisplay.VisibleToHouses")) value = opts.visibility;
        else if (!strcmp(key,"FactoryProgressDisplay.Pips")) value = opts.pips;
        else if (!strcmp(key,"FactoryProgressDisplay.Offset")) value = opts.offset;
        else if (!strcmp(key,"ProgressDisplay.Buildings.PipsShape")) value = opts.shape;
    }
    return std::snprintf(dest,size,"%s",value ? value : "");
}
struct FactoryOverlayProductType final : UnitTypeClass {
    UnitClass* product{};
    explicit FactoryOverlayProductType(const char* name) : UnitTypeClass(name) { Cost = 100; }
    ObjectClass* Create_One_Of(HouseClass* house) const override
    {
        product->House = house;
        return product;
    }
};
struct FactoryOverlayGameScope {
    bool previous;
    ~FactoryOverlayGameScope() { GameActive = previous; }
};
}

static void CheckFactoryOverlay()
{
    using namespace GameExtensions;
    namespace Overlay = GameExtensions::FactoryOverlay;
    FactoryOverlayGameScope gameScope{GameActive};
    GameActive = false;
    Verify(Overlay::Available(), "factory bars service available");
    HouseTypeClass country("P7COUNTRY");
    HouseClass owner(&country);
    owner.IsHuman = owner.IsPlayerControl = false;
    FactoryOverlayProductType item("P7ITEM");
    UnitClass product;
    product.Class = &item;
    item.product = &product;
    FactoryClass factory;
    Verify(factory.Set(item,owner,false) && factory.Get_Object() == &product && !factory.Completion(),
        "factory bars zero-progress fixture");
    BuildingTypeClass yard("P7YARD");
    yard.ToBuild = RTTI_UNITTYPE;
    yard.Size = BSIZE_21;
    yard.MaxStrength = 100;
    {
        BuildingClass building(&yard,&owner);
        building.IsActive = true;
        building.IsInLimbo = false;
        building.Strength = yard.MaxStrength;
        building.Factory = &factory;
        FactoryOverlayOptions opts{"yes","all","-1","5, -7","P7MISSING"};
        YR_SidebarConfigV2 cfg{"",&opts,FactoryOverlayRead,nullptr};
        Overlay::Configure(nullptr);
        Overlay::Bars bars{};
        Verify(!Overlay::Plan(building,bars), "factory bars remain disabled without configuration");
        const auto* api = Lookup<YR_FactoryBarsV1>(YR_FACTORY_BARS_SERVICE,1);
        YR_FactoryStyleV1 configured{};
        api->configure(&cfg,&configured);
        Verify(configured.enabled == 1 && configured.visibility == 7 && configured.frame == -1 &&
            configured.x == 5 && configured.y == -7 && !strcmp(configured.shape,"P7MISSING.shp"),
            "factory bars plugin configuration");
        Overlay::Configure(&cfg);
        Verify(Overlay::Plan(building,bars), "factory bars plan");
        Verify(bars.shape == reinterpret_cast<const ShapeSet*>(ObjectTypeClass::PipShapes) &&
            bars.frame == -1 && bars.x == 5 && bars.y == -7, "factory bars style and missing shape fallback");
        Verify(bars.count == 1 && bars.length > 0 && !bars.filled[0],
            "negative pip frame keeps native background only");
        opts.pips = "0";
        Overlay::Configure(&cfg);
        Verify(Overlay::Plan(building,bars) && bars.frame == 0 && bars.count == 1 &&
            bars.length > 0 && !bars.filled[0], "zero progress keeps background when top pip is valid");
        opts.visibility = "observer";
        Overlay::Configure(&cfg);
        Verify(!Overlay::Plan(building,bars), "factory bars honor house visibility");
        opts.enabled = "no";
        opts.visibility = "all";
        Overlay::Configure(&cfg);
        Verify(!Overlay::Plan(building,bars), "factory progress display can be disabled");
        Overlay::Configure(nullptr);
        Verify(!Overlay::Plan(building,bars), "factory bars clear configuration");
        {
            BuildingTypeClass plugin("P7PLUGIN");
            plugin.BuildCat=5;
            plugin.BuildLimit=1;
            CCINIClass rules;
            rules.Put_String("General","Plugins.Enabled","yes");
            rules.Put_String("P7YARD","Plugins.Enabled","yes");
            std::string catalogue="P7PLUGIN";
            for (int i=1;i<65;++i) catalogue+=",P7PLUGIN";
            rules.Put_String("P7YARD","Plugins.Types",catalogue.c_str());
            ConfigureScenarioDisplay(&rules);
            opts.enabled="yes";
            Overlay::Configure(&cfg);
            const int credits=owner.Available_Money();
            auto& work=building.PluginOrder;
            work={plugin.Fetch_Heap_ID(),owner.Fetch_ID(),50,100,1,2,90,1,0};
            owner.DefensePluginHost=building.Fetch_ID();
            int stage=-1;
            if (!GameModule().FindService(YR_UPGRADE_POLICY_SERVICE,1,sizeof(YR_UpgradePolicyV1))) {
                Verify(!UpgradeWork::DefenseProduct(owner,&stage) && stage==-1 &&
                    !UpgradeWork::DefenseReserved(owner) && !ProductionIndex::DefenseBusy(owner),
                    "missing upgrade provider exposes no plugin product or defense reservation");
                work=UpgradeWork::fresh;
                owner.DefensePluginHost=-1;
            } else {
                Verify(UpgradeWork::Option(building,64)==&plugin && !UpgradeWork::Option(building,65),
                    "plugin catalogue retains entries beyond the first 64");
                Verify(UpgradeWork::DefenseProduct(owner,&stage)==&plugin && stage==27 &&
                    UpgradeWork::DefenseReserved(owner) && ProductionIndex::DefenseBusy(owner),
                    "AI plugin reservation exposes its actual product and native progress");
                Verify(!factory.Set(plugin,owner,false) && factory.Get_Object()==&product,
                    "native combat factory cannot replace or duplicate the independently paid order");
                const auto before=work;
                yard.ToBuild=RTTI_BUILDINGTYPE;
                Verify(Overlay::Plan(building,bars) && bars.count==2 &&
                    bars.filled[1]==bars.length/2 && owner.Available_Money()==credits &&
                    !memcmp(&before,&work,sizeof work),
                    "AI defense factory bar projects progress without advancing or charging");
                static int visits;
                visits=0;
                ProductionIndex::VisitProgress(owner,[](const TechnoTypeClass& type,int progress) {
                    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE &&
                        static_cast<const BuildingTypeClass&>(type).BuildCat==5 && progress==27) ++visits;
                });
                Verify(visits==1,"observer production query includes AI defense plugin once");
                Verify(owner.FUN_0050B370(&plugin),"native production limit counts the reserved defense plugin");
                work.elapsed=work.frames;
                work.paid=work.cost;
                Verify(UpgradeWork::DefenseProduct(owner,&stage)==&plugin && stage==FactoryClass::STEP_COUNT,
                    "fully paid plugin retains completed progress without a second factory");
                work=before;
                UpgradeWork::Cancel(building,true);
                UpgradeWork::Cancel(building,true);
                Verify(owner.Available_Money()==credits+50 && owner.DefensePluginHost==-1 &&
                    !UpgradeWork::DefenseProduct(owner,&stage) && stage==-1 &&
                    !ProductionIndex::DefenseBusy(owner),"plugin cancellation releases and refunds once");
                Verify(!owner.FUN_0050B370(&plugin),"cancelled reservation leaves no phantom production count");
                work=before;
                ++work.owner;
                owner.DefensePluginHost=building.Fetch_ID();
                Verify(!UpgradeWork::DefenseReserved(owner) && owner.DefensePluginHost==-1,
                    "captured plugin order cannot occupy the new owner's defense lane");
                UpgradeWork::Tick(building);
                Verify(work.type==-1,"ownership mismatch retires the plugin before any production tick");
                UpgradeWork::Cancel(building,true);
                Verify(owner.Available_Money()==credits+50,"owner mismatch cannot refund another house's payment");
                const bool active=building.IsActive,limbo=building.IsInLimbo;
                const int strength=building.Strength;
                // Three lifecycle transitions, once per regression; a table would
                // still need each distinct host-state mutation and restoration.
                for (int state=0;state<3;++state) {
                    work=before;
                    owner.DefensePluginHost=building.Fetch_ID();
                    building.IsActive=state!=0;
                    building.IsInLimbo=state==1;
                    building.Strength=state==2 ? 0 : 100;
                    UpgradeWork::Tick(building);
                    Verify(work.type==-1 && owner.DefensePluginHost==-1 &&
                        owner.Available_Money()==credits+50 && !ProductionIndex::DefenseBusy(owner),
                        "invalid host retires a partial plugin without another installment or a destruction refund");
                    UpgradeWork::Tick(building);
                    Verify(work.type==-1 && owner.Available_Money()==credits+50,
                        "invalid host cannot restart or refund its retired plugin on another tick");
                }
                building.IsActive=active;
                building.IsInLimbo=limbo;
                building.Strength=strength;
                work=before;
                owner.DefensePluginHost=building.Fetch_ID();
                const auto queued=building.MissionQueue;
                building.MissionQueue=MISSION_DECONSTRUCTION;
                Verify(!UpgradeWork::DefenseReserved(owner),"pending sale immediately releases plugin projection");
                building.MissionQueue=queued;
                UpgradeWork::Cancel(building,false);
                work=before;
                work.type=BuildingTypes.Count();
                owner.DefensePluginHost=building.Fetch_ID();
                Verify(!UpgradeWork::DefenseReserved(owner),"invalid restored plugin type is never dereferenced");
                UpgradeWork::Cancel(building,false);
                work=before;
                ++work.paid;
                owner.DefensePluginHost=building.Fetch_ID();
                Verify(!UpgradeWork::DefenseReserved(owner),"malformed restored payment cannot keep the combat lane");
                UpgradeWork::Tick(building);
                Verify(work.type==-1 && owner.Available_Money()==credits+50,
                    "malformed payment cleanup neither charges nor refunds unverified credits");
            }
            ClearScenarioDisplay();
            Overlay::Configure(nullptr);
        }
        building.Factory = nullptr;
        building.IsInLimbo = true;
    }
    product.House = nullptr;
    product.Class = nullptr;
}
