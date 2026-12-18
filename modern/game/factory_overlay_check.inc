// SPDX-License-Identifier: GPL-3.0-or-later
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
        building.Factory = nullptr;
        building.IsInLimbo = true;
    }
    product.House = nullptr;
    product.Class = nullptr;
}
