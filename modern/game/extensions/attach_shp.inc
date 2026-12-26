// SPDX-License-Identifier: GPL-3.0-or-later
// Include inside PAE after Find, before Rebuild. attach_shp.h must have been
// included at file scope; Book::Phobos owns GameExtensions::AttachSHPTween shp.
//
// Integration: Rebuild declares SHPFold shp; its existing active-lease pass
// calls shp.Add(*r). At the committed (!preview) end call PublishSHP(u,p,shp).
// No additional pass, world scan, index, resource cache or allocation exists.
struct SHPFold {
    double product=1.;
    int transition{};
    void Add(const RuleData& rule) noexcept {
        if (rule.struct_size<sizeof(YR_AttachLifecycleRuleV1)) return;
        const auto& tail=*reinterpret_cast<const YR_AttachLifecycleRuleV1*>(&rule);
        const double factor=tail.shp_scale_multiplier;
        if (!std::isfinite(factor) || factor<=0. || factor==1.) return;
        // Match Mix's ordered product and final float-domain clamp. Preserve
        // overflow as positive infinity until publication (later tiny factors
        // must not recover an already-overflowed ordered product).
        constexpr double largest=(std::numeric_limits<double>::max)();
        product=!std::isfinite(product) || (factor>1. && product>largest/factor)
            ? (std::numeric_limits<double>::infinity)() : product*factor;
        transition=(std::max)(transition,(std::max)(0,tail.shp_scale_transition));
    }
    double Value() const noexcept {
        return std::clamp(product,double((std::numeric_limits<float>::denorm_min)()),
            double((std::numeric_limits<float>::max)()));
    }
};
static bool SHPSupported(const TechnoClass& u) noexcept {
    return u.Fetch_RTTI()==RTTI_UNIT && u.TClass && !u.TClass->IsVoxel;
}
static void PublishSHP(TechnoClass& u,State& state,const SHPFold& fold) noexcept {
    // The neutral path does no floating-point work or redraw maintenance.
    if (!SHPSupported(u)) {state.shp={};return;}
    if (fold.product==1. && state.shp.target==1. && state.shp.from==1.) return;
    if (state.shp.Set(fold.Value(),fold.transition,int64_t(Frame))) u.Mark(MARK_CHANGE);
}
static double SHPScale(const TechnoClass& u) noexcept {
    const auto* p=Find(u);
    return p && p->inputs.rules==rulesEpoch && !u.DestructionSettled && SHPSupported(u) ? p->shp.Value(int64_t(Frame)) : 1.;
}
static bool SHPAnimating(const TechnoClass& u) noexcept {
    const auto* p=Find(u);
    return p && p->inputs.rules==rulesEpoch && !u.DestructionSettled && SHPSupported(u) && p->shp.Animating(int64_t(Frame));
}
static double SHPBoundsScale(const TechnoClass& u) noexcept {
    const auto* p=Find(u);
    if (!p || p->inputs.rules!=rulesEpoch || u.DestructionSettled || !SHPSupported(u) || !p->shp.Valid()) return 1.;
    return p->shp.Animating(int64_t(Frame)) ? (std::max)(p->shp.from,p->shp.target) : p->shp.target;
}
// Cost/lifetime contract:
// - Add piggybacks the existing changed-recipient active-lease fold; one
//   finite multiplier and maximum per SHP lease, no new collection traversal.
// - Draw reads five scalars in O(1); no AE means the existing null-book check.
// - During an active transition the normal simulation update must Mark_CHANGE
//   this recipient via SHPAnimating; drawing never advances its state.
// - Enclosing book reset owns invalidation. Restore validates Valid() before
//   publication. Persist the tween to avoid a visible jump on strict-version
//   save/load; scalar additions require the normal layout/format bump.
