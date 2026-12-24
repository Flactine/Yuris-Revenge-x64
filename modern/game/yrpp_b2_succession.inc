// SPDX-License-Identifier: GPL-3.0-or-later
// Only the defeat branch arms a transfer. Scripted destruction remains
// unchanged. Consume the slot before any capture can re-enter Blowup_All.
namespace GameExtensions::Battle::Succession {
static thread_local int pending=-1;
static HouseClass* Eligible(const HouseClass& from,int slot) {
    if (unsigned(slot)>=unsigned(Houses.Count())) return nullptr;
    auto* h=Houses[slot];
    if (!h || h==&from || !h->Class || h->Class->IsMultiplayPassive || h->IsDefeated ||
        !h->IsStarted || h->HeapID!=slot) return nullptr;
    const auto* lobby=YR::Spawn::Current();
    return lobby && lobby->HasRoster() && lobby->Observer(slot) ? nullptr : h;
}
static void Defeat(HouseClass& from) {
    if (Session.Type==GAME_NORMAL || !Enabled(YR_B_ECONOMY) || !from.Class ||
        from.Class->IsMultiplayPassive || from.IsDefeated) {
        from.Blowup_All();
        return;
    }
    const auto* lobby=YR::Spawn::Current();
    if (lobby && lobby->HasRoster() && lobby->Observer(from.HeapID)) {
        from.Blowup_All();
        return;
    }
    const int slot=Rally::Index(YR_B_ECON_SUCCESSOR,&from,Houses.Count());
    auto* to=Eligible(from,slot);
    const int id=to ? to->Fetch_ID() : -1;
    pending=to ? slot : -1;
    from.Blowup_All();
    pending=-1;
    if (id<0 || !(to=Eligible(from,slot)) || to->Fetch_ID()!=id) return;
    const int balance=from.Available_Money();
    if (balance<=0) return;
    // Debit only the funds actually available. Restore any overflow the
    // recipient cannot hold, without manufacturing duplicate inventory.
    B2::Transfer(B2::Choices(),from.HeapID,slot,balance,
        [&](int amount) { return from.Spend_Money(amount); },
        [&](int paid) { return YR::Common::Economy::Engine::SettleCredits(*to,paid).actual; },
        [&](int excess) { from.Refund_Money(excess); });
}
static bool Inherit(TechnoClass& actor,HouseClass& from,int slot) {
    if (actor.House!=&from || !actor.IsActive || actor.IsInLimbo || actor.Strength<=0 ||
        actor.IsMindControlled() || !actor.TClass) return false;
    auto* to=Eligible(from,slot);
    if (!to || !Advice::Policy(YR_B_ECON_INHERIT,&from,actor.TClass->Fetch_Heap_ID(),slot,&actor))
        return false;
    // Captured is authoritative for tracking, missions, attached state and
    // ownership events. Do not touch an object after those callbacks.
    return actor.Captured(to,false);
}
}
