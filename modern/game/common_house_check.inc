// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_house.h"
#include "game/common_house_sync.h"
#include "game/common_economy.h"
#include "game/ares_income.h"
#include "game/common_production.h"
#include "persistence/stream_fixture.h"
#include "tiberium.h"

namespace CommonHouseChecks {
using namespace YR::Common;
static HouseClass* account;
static bool denied;
static void OnMap(const MapNotice&) noexcept {
    denied = !Economy::Adjust(*account, 5).actual && !Economy::Refund(*account, 1).actual;
}

static void Airport(HouseClass& owner) {
    namespace P = YR::Common::Production;
    AircraftOrder first("CH_PAD"), second("CH_PAD2");
    first.IsAirportBound = second.IsAirportBound = true;
    first.BuildLimit = second.BuildLimit = 10;
    const int original = Rule->PadAircraft.Count(), docks = owner.AirportDocks;
    Rule->PadAircraft.Add(&first);
    Rule->PadAircraft.Add(&second);
    owner.AirportDocks = 8;
    auto &counter = owner.AAQuantity;
    auto bytes = [&] {
        StreamFixture stream;
        ULARGE_INTEGER length{};
        Check(SUCCEEDED(counter.Save(&stream)) && SUCCEEDED(stream.Seek({}, STREAM_SEEK_CUR, &length)) &&
            SUCCEEDED(stream.Seek({}, STREAM_SEEK_SET, nullptr)), "serialize airport counter");
        std::vector<unsigned char> data(size_t(length.QuadPart));
        Check(SUCCEEDED(Read_Exact(&stream, data.data(), ULONG(data.size()))), "read airport counter bytes");
        return data;
    };
    const auto empty = bytes();
    {
        Detail::PresentationScope local;
        Check(P::Limit(owner, first) == P::Reason::Allowed && P::Limit(owner, second) == P::Reason::Allowed &&
            !counter.Value(-1) && !counter.Value(INT_MAX), "unallocated airport counts read zero");
    }
    Check(empty.size() == 2 * sizeof(int) && bytes() == empty, "sidebar limit preserves every counter byte");
    owner.AirportDocks = 2;
    {
        Queue queue(owner, first);
        Check(queue.Add(second) && P::Limit(owner, first) == P::Reason::QueueLimit &&
            queue.factory.Remove_From_Queue(&second) && P::Limit(owner, second) == P::Reason::Allowed,
            "first production and cancellation share airport slots across types");
    }
    Check(bytes() == empty, "cancelled production does not allocate an active aircraft counter");
    counter.Increment(first.Fetch_Heap_ID());
    counter.Increment(second.Fetch_Heap_ID());
    const auto full = bytes();
    StreamFixture image;
    const bool saved = SUCCEEDED(counter.Save(&image)) && SUCCEEDED(image.Seek({}, STREAM_SEEK_SET, nullptr));
    counter.Clear();
    Check(saved && P::Limit(owner, first) == P::Reason::Allowed && SUCCEEDED(counter.Load(&image)) &&
        bytes() == full && P::Limit(owner, second) == P::Reason::QueueLimit &&
        counter.Value(first.Fetch_Heap_ID()) == 1 && counter.Value(second.Fetch_Heap_ID()) == 1,
        "airport counts round trip after the first real writes");
    counter.Decrement(first.Fetch_Heap_ID());
    counter.Decrement(second.Fetch_Heap_ID());
    Rule->PadAircraft.Set_Active(original);
    owner.AirportDocks = docks;
}

static void Sync(HouseClass& owner, HouseClass& other, BuildingClass& subject, BuildingClass& peer) {
    const auto random = Scen->RandomNumber;
    const auto savedCRC = DAT_00AC51FC;
    const auto savedRandom = DAT_00AFA26C;
    const auto debug = Game::EnableMPSyncDebug;
    auto* player = PlayerPtr;
    const bool observer = Session.MultiplayerObserver;
    Game::EnableMPSyncDebug = 0;
    const auto sample = [&] {
        Scen->RandomNumber = random;
        Compute_Game_CRC();
        return DAT_00AC51FC;
    };
    PlayerPtr = &owner;
    Session.MultiplayerObserver = false;
    const auto baseline = sample();
    const auto beforeWorker = Scen->RandomNumber.Diagnostic_State_Hash();
    DAT_00AC51FC = baseline ^ 1;
    std::thread worker([] { Compute_Game_CRC(); });
    worker.join();
    Check(DAT_00AC51FC == (baseline ^ 1) && beforeWorker == Scen->RandomNumber.Diagnostic_State_Hash(),
        "worker cannot overwrite the shared network CRC or advance the simulation");
    DAT_00AC51FC = baseline;
    PlayerPtr = &other;
    Session.MultiplayerObserver = true;
    Check(sample() == baseline, "live network CRC ignores local player and observer");
    Rule->IQTogglePower ^= 1;
    Check(sample() != baseline, "live network CRC detects effective AI rule changes");
    Rule->IQTogglePower ^= 1;
    Check(sample() == baseline, "restoring AI rules restores live CRC");
    --subject.Strength;
    Check(sample() != baseline, "live network CRC detects one point of health");
    ++subject.Strength;
    subject.IsOn = false;
    const auto manual = sample();
    subject.IsOn = true;
    peer.IsOn = false;
    const auto swapped = sample();
    Check(manual != baseline && swapped != baseline && swapped != manual,
        "live network CRC distinguishes switched sites at equal grid totals");
    peer.IsOn = true;
    subject.IsPoweredOn = false;
    const auto automatic = sample();
    Check(automatic != baseline && automatic != manual, "live network CRC distinguishes automatic and manual outages");
    subject.IsPoweredOn = true;
    {
        UnitClass vehicle;
        vehicle.Strength = 50;
        const auto full = sample();
        --vehicle.Strength;
        Check(sample() != full, "live network CRC detects vehicle health without movement");
    }
    subject.DestructionSettled = !subject.DestructionSettled;
    Check(sample() != baseline, "live network CRC detects destruction settlement");
    subject.DestructionSettled = !subject.DestructionSettled;
    owner.Power ^= 1;
    Check(sample() != baseline, "live network CRC detects grid changes");
    owner.Power ^= 1;
    Check(sample() == baseline, "restored simulation reproduces live CRC");
    PlayerPtr = player;
    Session.MultiplayerObserver = observer;
    Game::EnableMPSyncDebug = debug;
    DAT_00AC51FC = savedCRC;
    DAT_00AFA26C = savedRandom;
    Scen->RandomNumber = random;
    Check(NetworkProtocol::Matches_Build(0x640700CCu) &&
        !NetworkProtocol::Matches_Build(0x640700CBu) &&
        !NetworkProtocol::Matches_Build(0x640700CAu) &&
        !NetworkProtocol::Matches_Build(0x640700C9u) &&
        !NetworkProtocol::Matches_Build(0x640700C8u) &&
        !NetworkProtocol::Matches_Build(0x640700C7u) &&
        !NetworkProtocol::Matches_Build(0x640700C6u) &&
        !NetworkProtocol::Matches_Build(0x640700C5u) &&
        !NetworkProtocol::Matches_Build(0x640700C4u) &&
        !NetworkProtocol::Matches_Build(0x640700C3u) &&
        !NetworkProtocol::Matches_Build(0x640700C2u) &&
        !NetworkProtocol::Matches_Build(0x640700C1u) &&
        !NetworkProtocol::Matches_Build(0x640700C0u) &&
        !NetworkProtocol::Matches_Build(0x640700BFu) &&
        !NetworkProtocol::Matches_Build(0x640700BEu) &&
        !NetworkProtocol::Matches_Build(0x640700BDu) &&
        !NetworkProtocol::Matches_Build(0x640700BCu) &&
        !NetworkProtocol::Matches_Build(0x640700BBu) &&
        !NetworkProtocol::Matches_Build(0x640700BAu) &&
        !NetworkProtocol::Matches_Build(0x640700B9u) &&
        !NetworkProtocol::Matches_Build(0x640700B8u) &&
        !NetworkProtocol::Matches_Build(0x640700B7u) &&
        !NetworkProtocol::Matches_Build(0x640700B6u) &&
        !NetworkProtocol::Matches_Build(0x640700B5u) &&
        !NetworkProtocol::Matches_Build(0x640700B4u) &&
        !NetworkProtocol::Matches_Build(0x640700B3u) &&
        !NetworkProtocol::Matches_Build(0x640700B2u) &&
        !NetworkProtocol::Matches_Build(0x640700B1u) &&
        !NetworkProtocol::Matches_Build(0x640700B0u) &&
        !NetworkProtocol::Matches_Build(0x640700AFu) &&
        !NetworkProtocol::Matches_Build(0x640700AEu) &&
        !NetworkProtocol::Matches_Build(0x640700ADu) &&
        !NetworkProtocol::Matches_Build(0x640700ABu) &&
        !NetworkProtocol::Matches_Build(0x640700A9u) &&
        !NetworkProtocol::Matches_Build(0x640700A4u) &&
        !NetworkProtocol::Matches_Build(0x640700A2u) &&
        !NetworkProtocol::Matches_Build(0x64070038u) &&
        !NetworkProtocol::Matches_Build(0x64070037u) &&
        !NetworkProtocol::Matches_Build(0x64070036u) &&
        !NetworkProtocol::Matches_Build(0x64070035u) &&
        !NetworkProtocol::Matches_Build(0x64070034u) &&
        !NetworkProtocol::Matches_Build(0x640700A1u) &&
        !NetworkProtocol::Matches_Build(0x640700A0u) &&
        !NetworkProtocol::Matches_Build(0x6407009Fu) &&
        !NetworkProtocol::Matches_Build(0x6407009Eu) &&
        !NetworkProtocol::Matches_Build(0x6407009Du) &&
        !NetworkProtocol::Matches_Build(0x6407009Cu) &&
        !NetworkProtocol::Matches_Build(0x6407009Bu) &&
        !NetworkProtocol::Matches_Build(0x6407009Au) &&
        !NetworkProtocol::Matches_Build(0x64070099u) &&
        !NetworkProtocol::Matches_Build(0x64070033u) &&
        !NetworkProtocol::Matches_Build(0x64070032u) &&
        !NetworkProtocol::Matches_Build(0x64060032u) &&
        !NetworkProtocol::Matches_Build(0x64060031u) &&
        !NetworkProtocol::Matches_Build(0x6405009Au) &&
        !NetworkProtocol::Matches_Build(0x64050099u) &&
        !NetworkProtocol::Matches_Build(0x64050098u) &&
        !NetworkProtocol::Matches_Build(0x64050097u) &&
        !NetworkProtocol::Matches_Build(0x64050096u) &&
        !NetworkProtocol::Matches_Build(0x64050095u) &&
        !NetworkProtocol::Matches_Build(0x64050094u) &&
        !NetworkProtocol::Matches_Build(0x64050093u) &&
        !NetworkProtocol::Matches_Build(0x64050092u) &&
        !NetworkProtocol::Matches_Build(0x64050091u) &&
        !NetworkProtocol::Matches_Build(0x64050090u) &&
        !NetworkProtocol::Matches_Build(0x6405008Fu) &&
        !NetworkProtocol::Matches_Build(0x6405008Eu) &&
        !NetworkProtocol::Matches_Build(0x6405008Du) &&
        !NetworkProtocol::Matches_Build(0x6405008Cu) &&
        !NetworkProtocol::Matches_Build(0x6405008Bu) &&
        !NetworkProtocol::Matches_Build(0x6405008Au) &&
        !NetworkProtocol::Matches_Build(0x64050089u) &&
        !NetworkProtocol::Matches_Build(0x64050088u) &&
        !NetworkProtocol::Matches_Build(0x64050087u) &&
        !NetworkProtocol::Matches_Build(0x64050086u) &&
        !NetworkProtocol::Matches_Build(0x64050085u) &&
        !NetworkProtocol::Matches_Build(0x64050084u) &&
        !NetworkProtocol::Matches_Build(0x64050083u) &&
        !NetworkProtocol::Matches_Build(0x64050082u) &&
        !NetworkProtocol::Matches_Build(0x64050081u) &&
        !NetworkProtocol::Matches_Build(0x64050080u) &&
        !NetworkProtocol::Matches_Build(0x6405007Fu) &&
        !NetworkProtocol::Matches_Build(0x6405007Eu) &&
        !NetworkProtocol::Matches_Build(0x6405007Du) &&
        !NetworkProtocol::Matches_Build(0x6405007Cu) &&
        !NetworkProtocol::Matches_Build(0x6405007Bu) &&
        !NetworkProtocol::Matches_Build(0x6405007Au) &&
        !NetworkProtocol::Matches_Build(0x64050079u) &&
        !NetworkProtocol::Matches_Build(0x64050078u) &&
        !NetworkProtocol::Matches_Build(0x64050077u) &&
        !NetworkProtocol::Matches_Build(0x64050076u) &&
        !NetworkProtocol::Matches_Build(0x64050075u) &&
        !NetworkProtocol::Matches_Build(0x64050074u) &&
        !NetworkProtocol::Matches_Build(0x64050073u) &&
        !NetworkProtocol::Matches_Build(0x64050072u) &&
        !NetworkProtocol::Matches_Build(0x64050071u) &&
        !NetworkProtocol::Matches_Build(0x64050070u) &&
        !NetworkProtocol::Matches_Build(0x6405006Fu) &&
        !NetworkProtocol::Matches_Build(0x6405006Eu) &&
        !NetworkProtocol::Matches_Build(0x6405006Du) &&
        !NetworkProtocol::Matches_Build(0x6405006Cu) &&
        !NetworkProtocol::Matches_Build(0x6405006Bu) &&
        !NetworkProtocol::Matches_Build(0x6405006Au) &&
        !NetworkProtocol::Matches_Build(0x64050069u) &&
        !NetworkProtocol::Matches_Build(0x64050068u) &&
        !NetworkProtocol::Matches_Build(0x64050067u) &&
        !NetworkProtocol::Matches_Build(0x64050066u) &&
        !NetworkProtocol::Matches_Build(0x64050065u) &&
        !NetworkProtocol::Matches_Build(0x64050064u) &&
        !NetworkProtocol::Matches_Build(0x64050063u) &&
        !NetworkProtocol::Matches_Build(0x64050062u) &&
        !NetworkProtocol::Matches_Build(0x64050061u) &&
        !NetworkProtocol::Matches_Build(0x64050060u) &&
        !NetworkProtocol::Matches_Build(0x6405005Fu) &&
        !NetworkProtocol::Matches_Build(0x6405005Eu) &&
        !NetworkProtocol::Matches_Build(0x6405005Du) &&
        !NetworkProtocol::Matches_Build(0x6405005Cu) &&
        !NetworkProtocol::Matches_Build(0x6405005Bu) &&
        !NetworkProtocol::Matches_Build(0x6405005Au) &&
        !NetworkProtocol::Matches_Build(0x64050059u) &&
        !NetworkProtocol::Matches_Build(0x64050058u) &&
        !NetworkProtocol::Matches_Build(0x64050057u) &&
        !NetworkProtocol::Matches_Build(0x64050056u) &&
        !NetworkProtocol::Matches_Build(0x64050055u) &&
        !NetworkProtocol::Matches_Build(0x64050054u) &&
        !NetworkProtocol::Matches_Build(0x64050053u) &&
        !NetworkProtocol::Matches_Build(0x64050052u) &&
        !NetworkProtocol::Matches_Build(0x64050051u) &&
        !NetworkProtocol::Matches_Build(0x64050050u) &&
        !NetworkProtocol::Matches_Build(0x6405004Fu) &&
        !NetworkProtocol::Matches_Build(0x6405004Eu) &&
          !NetworkProtocol::Matches_Build(0x6405004Du) &&
          !NetworkProtocol::Matches_Build(0x6405004Cu) &&
          !NetworkProtocol::Matches_Build(0x6405004Bu) &&
          !NetworkProtocol::Matches_Build(0x6405004Au) &&
          !NetworkProtocol::Matches_Build(0x64050049u) &&
          !NetworkProtocol::Matches_Build(0x64050048u) &&
        !NetworkProtocol::Matches_Build(0x64050047u) &&
        !NetworkProtocol::Matches_Build(0x64050046u) &&
        !NetworkProtocol::Matches_Build(0x64050045u) &&
        !NetworkProtocol::Matches_Build(0x64050044u) &&
        !NetworkProtocol::Matches_Build(0x64050043u) &&
        !NetworkProtocol::Matches_Build(0x64050042u) &&
        !NetworkProtocol::Matches_Build(0x64050041u) &&
        !NetworkProtocol::Matches_Build(0x64050040u) &&
        !NetworkProtocol::Matches_Build(0x6405003Fu) &&
        !NetworkProtocol::Matches_Build(0x6405003Eu) &&
        !NetworkProtocol::Matches_Build(0x6405003Du) &&
        !NetworkProtocol::Matches_Build(0x6405003Cu) &&
        !NetworkProtocol::Matches_Build(0x6405003Bu) &&
        !NetworkProtocol::Matches_Build(0x6405003Au) &&
        !NetworkProtocol::Matches_Build(0x64050039u) &&
        !NetworkProtocol::Matches_Build(0x64050038u) &&
        !NetworkProtocol::Matches_Build(0x64050037u) &&
        !NetworkProtocol::Matches_Build(0x64050036u) &&
        !NetworkProtocol::Matches_Build(0x64050035u) &&
        !NetworkProtocol::Matches_Build(0x64050034u) &&
        !NetworkProtocol::Matches_Build(0x64050033u) &&
        !NetworkProtocol::Matches_Build(0x64050032u) &&
        !NetworkProtocol::Matches_Build(0x64050031u) &&
        !NetworkProtocol::Matches_Build(0x64050030u) &&
        !NetworkProtocol::Matches_Build(0x6405002Fu) &&
        !NetworkProtocol::Matches_Build(0x6405002Eu) &&
        !NetworkProtocol::Matches_Build(0x6405002Du) && !NetworkProtocol::Matches_Build(0x6405002Cu) && !NetworkProtocol::Matches_Build(0x6405002Bu) && !NetworkProtocol::Matches_Build(0x6405002Au) &&
        !NetworkProtocol::Matches_Build(0x64050029u) &&
        !NetworkProtocol::Matches_Build(0x64050028u) &&
        !NetworkProtocol::Matches_Build(0x64050022u) &&
        !NetworkProtocol::Matches_Build(0x64050020u) &&
        !NetworkProtocol::Matches_Build(0x6401001Du) && !NetworkProtocol::Matches_Build(0x6401001Cu) &&
        !NetworkProtocol::Matches_Build(0xffffffffu), "command handshake rejects prior and unknown builds");
}
}

static void CheckCommonHouse(HouseClass& owner) {
    using namespace YR::Common;
    namespace H = YR::Common::House;
    namespace E = YR::Common::Economy;
    Engine::Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    HouseTypeClass country("CH_BANK"), other("CH_OTHER");
    country.IncomeMult = 1;
    HouseClass bank(&country), rival(&other);
    bank.Credits = 0;
    Check(!E::Adjust(bank, 5).actual && !E::Refund(bank, 5).actual, "no public settlement during initialization");
    bank.Refund_Money(10);
    start.Commit();
    Check(H::Between(bank, nullptr) == H::Relation::Unknown && H::Between(bank, &bank) == H::Relation::Self,
        "missing house and self differ");
    bank.Add_Starting_Allies(rival.Spy_Mask());
    Check(H::Between(bank, &rival) == H::Relation::Ally && H::Between(rival, &bank) == H::Relation::Enemy,
        "alliance queries preserve direction");
    auto* previousViewer = PlayerPtr;
    PlayerPtr = &bank;
    const bool friendly = H::FriendlyToViewer(rival);
    PlayerPtr = &rival;
    Check(friendly && !H::FriendlyToViewer(bank) && H::Between(bank, &rival) == H::Relation::Ally,
        "viewer changes do not reverse simulation allegiance");
    PlayerPtr = previousViewer;
    bank.Make_Enemy(&rival, false);
    Check(H::Between(bank, &rival) == H::Relation::Enemy, "alliance removal is immediately visible");
    other.IsMultiplayPassive = true;
    rival.IsDefeated = true;
    Check(H::Between(bank, &rival) == H::Relation::Neutral && H::Defeated(rival) &&
        !E::Adjust(rival, 5).actual, "passive and defeated states remain independent");
    other.IsMultiplayPassive = rival.IsDefeated = false;

    CommonHouseChecks::account = &bank;
    CommonHouseChecks::denied = false;
    Detail::Observers<MapNotice> notices;
    notices.Add(0, CommonHouseChecks::OnMap);
    notices.Publish({75, 0, 0, Scenario()});
    CommonHouseChecks::account = nullptr;
    Check(CommonHouseChecks::denied && bank.Credits == 10, "notification cannot adjust or refund");
    {
        Detail::PresentationScope local;
        Check(!E::Adjust(bank, -1).actual && !E::Refund(bank, 1).actual, "display cannot settle cash");
    }
    bool blocked = false;
    std::thread worker([&] { blocked = !E::Adjust(bank, 1).actual && !E::Refund(bank, 1).actual; });
    worker.join();
    Check(blocked && !E::Refund(bank, -1).actual && !E::Refund(bank, INT_MAX).actual && bank.Credits == 10,
        "worker, negative and overflowing refunds rejected");
    bank.Credits = INT_MAX - 1000;
    const auto capped = E::Adjust(bank, 1000);
    Check(capped.actual == 873 && bank.Credits == 2147483520 && E::Available(bank) == bank.Credits,
        "income stops at the largest safe float balance");
    bank.Credits = INT_MAX - 1000;
    Check(E::Refund(bank, 1000).actual == capped.actual && bank.Credits == 2147483520 &&
        E::Available(bank) == bank.Credits && !E::Refund(bank, 1).actual,
        "refund and income share a ceiling and report only posted cash");
    bank.Refund_Money(-10);
    Check(bank.Credits == 2147483510, "signed startup settlement remains exact");
    for (int balance : {16777215, 16777216, 16777217, 16777219, 100000000}) {
        bank.Credits = balance;
        const auto spent = bank.CreditsSpent;
        Check(E::Adjust(bank, -1).actual == -1 && bank.Credits == balance - 1 &&
            bank.CreditsSpent == spent + 1 && E::Refund(bank, 1).actual == 1 && bank.Credits == balance,
            "single-credit debit and refund stay exact across float boundaries");
    }
    bank.Credits = 10;
    const auto income = E::Adjust(bank, 20);
    const auto expense = E::Adjust(bank, -40);
    Check(income.reason == E::Reason::Income && income.actual == 20 && expense.reason == E::Reason::Expense &&
        expense.actual == -30 && !E::Adjust(bank, -1).actual && !E::Available(bank), "expense capped at actual balance");
    const auto refund = E::Refund(bank, 30);
    Check(refund.reason == E::Reason::Refund && refund.actual == 30, "refund records liquid amount");
    {
        VehicleOrder order("CH_ORDER");
        FactoryClass factory;
        auto* paid = new Product(order, bank, RTTI_UNIT);
        paid->PurchasePrice = 20;
        bank.Spend_Money(20);
        factory.Set(*paid);
        Check(factory.Abandon() && !factory.Abandon() && bank.Credits == 30, "paid product cancellation refunds once");
    }
    {
        TiberiumClass ore("CH_ORE");
        ore.CreditValue = 10;
        BuildingTypeClass silo("CH_SILO");
        silo.UseStorage = true;
        silo.Capacity = 2;
        BuildingClass dock(&silo, &bank);
        bank.IsHuman = true;
        AresIncome::Register(bank, dock);
        AresIncome::Deposit(bank, dock, 3, ore.HeapID);
        Check(!E::Stock(bank).Free() && E::Stock(bank).used == 2 && E::Available(bank) == 50,
            "silo capacity discards overflow");
        bank.Credits = INT_MAX - 1000;
        Check(E::Refund(bank, 1000).actual == 853 && E::Available(bank) == 2147483520 &&
            !E::Adjust(bank, 1).actual, "refund reserves stock value before rounding cash");
        ore.CreditValue = 96;
        bank.Credits = INT_MAX - 1000;
        Check(E::Adjust(bank, 1000).actual == 681 && E::Available(bank) == 2147483520 &&
            !E::Refund(bank, 1).actual, "separately rounded cash and ore cannot wrap available money");
        ore.CreditValue = 10;
        bank.Credits = 16777217;
        Check(E::Adjust(bank, -1).actual == -1 && bank.Credits == 16777216 && E::Stock(bank).used == 2,
            "large liquid debit leaves inventory intact");
        Check(E::Adjust(bank, -16777222).actual == -16777222 && E::Available(bank) == 14 &&
            bank.Credits == 4 && bank.Available_Storage() == 1,
            "inventory expense returns change");
        Check(E::Adjust(bank, LLONG_MIN).actual == -14 && !E::Available(bank) && !bank.StorageSupply,
            "insufficient mixed balance reports only settled credits");
        AresIncome::Remove(bank, dock, false);
        Check(!E::Stock(bank).capacity && !bank.StorageSupply, "removed silo leaves neither stock nor supply");
    }
    bank.Credits = 10000;
    CommonHouseChecks::Airport(bank);
    bank.Power = 10;
    bank.Drain = 11;
    Check(H::Power(bank).Low() && !H::Power(bank).Outage(), "low grid is distinct from outage");
    bank.CreatePowerOutage(10);
    Check(H::Power(bank).blackout, "timed blackout is visible");
    bank.CreatePowerOutage(0);
    bank.Power = 11;
    Check(!H::Power(bank).Outage() && !H::Power(bank).Low(), "power recovers at equality");

    BuildingTypeClass plant("CH_PLANT"), upgrade("CH_UP");
    plant.MaxStrength = 100;
    plant.ToBuild = RTTI_UNITTYPE;
    UnitTypeClass car("CH_CAR");
    CCINIClass ini;
    ini.Put_String(car.Name(), "PoweredBy", plant.Name());
    car.TechnoTypeClass::Read_INI(ini);
    CommonSyncChecks::Site first(plant, bank), second(plant, bank);
    first.Strength = second.Strength = 100;
    first.IsActive = second.IsActive = first.WasOnline = second.WasOnline = true;
    first.Upgrades[0] = &upgrade;
    first.UpgradeLevel = 1;
    BuildingIndex::Synchronize(&first);
    BuildingIndex::Synchronize(&second);
    const auto candidate = H::Index::NextFactory(bank, RTTI_UNITTYPE, false, 0);
    Check(candidate.site == &first && H::Index::Upgrade(bank, upgrade.HeapID) && !H::Index::Jammed(first) &&
        H::SwitchedOn(first) && H::Index::Supplied(bank, car), "indexed factory, upgrade, switch and supply");
    BuildingIndex::Remove(&first);
    const auto next = H::Index::NextFactory(bank, RTTI_UNITTYPE, false, candidate.token);
    Check(next.site == &second && !H::Index::Upgrade(bank, upgrade.HeapID) && H::Index::Supplied(bank, car),
        "removed candidate resumes by token, backup provider remains");
    second.House = &rival;
    BuildingIndex::Synchronize(&second);
    Check(H::Owner(second) == &rival && !H::Index::Supplied(bank, car) && H::Index::Supplied(rival, car) &&
        !H::Index::NextFactory(bank, RTTI_UNITTYPE, false, 0).site, "capture transfers last provider and factory");
    BuildingIndex::Remove(&second);
    second.House = &bank;
    first.Upgrades[0] = nullptr;
    first.UpgradeLevel = 0;
    CommonHouseChecks::Sync(owner, rival, first, second);
    Engine::Retire();
}
