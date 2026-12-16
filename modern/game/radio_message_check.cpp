// SPDX-License-Identifier: GPL-3.0-or-later
// Compile with check_radio_messages.ps1. The generated include contains the
// production radio transport, Foot receive and Aircraft receive bodies verbatim.
// Small subsystem stand-ins let those bodies run without starting the game.
#include "radio.hh"
#include "mission.hh"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <vector>

static_assert(sizeof(void *) == 8 && sizeof(RadioMessageParam) == sizeof(void *));
static_assert(std::is_signed_v<RadioMessageParam>);

#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); std::abort(); \
} } while (false)

class RadioClass;
class TechnoClass;
class BuildingClass;
struct TechnoTypeClass {};
enum { RTTI_NONE, RTTI_BUILDING, RTTI_CELL };
constexpr int COORD_NONE = 0;
struct Cell {
    int value;
    Cell(int v = 0) : value(v) {}
    bool operator==(Cell other) const { return value == other.value; }
};
class ObjectClass {
public:
    virtual ~ObjectClass() = default;
    virtual int Center_Coord() const { return 1; }
    virtual int Fetch_RTTI() const { return RTTI_NONE; }
    virtual TechnoTypeClass const * Techno_Type_Class() const { return nullptr; }
    virtual RadioMessageType Receive_Message(RadioClass *, RadioMessageType, RadioMessageParam &) { return RADIO_STATIC; }
};
using AbstractClass = ObjectClass;
struct Links : std::vector<TechnoClass *> {
    Links() : std::vector<TechnoClass *>(1, nullptr) {}
    int Length() const { return static_cast<int>(size()); }
};
int LParam = 0;
class RadioClass : public ObjectClass {
public:
    Links RadioLinks;
    int RadioLinkCount() const { return RadioLinks.Length(); }
    virtual RadioMessageType Transmit_Message(RadioMessageType, RadioMessageParam &, RadioClass * = nullptr);
    virtual RadioMessageType Transmit_Message(RadioMessageType, RadioClass *);
    virtual RadioMessageType Transmit_Message(RadioMessageType);
    void SendToEachLink(RadioMessageType);
    bool HasAnyLink() const { return RadioLinks[0] != nullptr; }
    TechnoClass * FUN_0065AD30(int i) { return RadioLinks[i]; }
};
class TechnoClass : public RadioClass {
public:
    TechnoTypeClass const * Techno_Type_Class() const override { return &type; }
    void Unselect() {}
private:
    TechnoTypeClass type;
};
class BuildingClass : public TechnoClass {};
template<class T> T Dynamic_Cast(ObjectClass * p) { return static_cast<T>(p); }
struct Motion {
    bool moving = false;
    bool Is_Moving() const { return moving; }
};
class FootClass : public TechnoClass {
    using BASECLASS = TechnoClass;
public:
    AbstractClass * NavCom = nullptr;
    Motion motion;
    Motion * Locomotion = &motion;
    Cell PositionCell{0};
    bool IsRotating = false;
    bool IsTethered = false;
    MissionType Mission = MISSION_GUARD;
    MissionType MissionQueue = MISSION_NONE;
    MissionType CurrentMission = MISSION_GUARD;
    RadioMessageType Receive_Message(RadioClass *, RadioMessageType, RadioMessageParam &) override;
    void Assign_Destination(AbstractClass * p) { NavCom = p; }
    void Assign_Target(AbstractClass *) {}
    MissionType Get_Mission() const { return Mission; }
    void QueueMission(MissionType m, bool) { MissionQueue = m; }
    bool Ready_To_Next_Mission() const { return true; }
    void Commence() {}
    void Scatter(int, bool, bool) {}
    void Shorten_Mission_Timer() {}
};
class CellClass : public ObjectClass {
public:
    BuildingClass * Cell_Building() const { return nullptr; }
};
struct MapStub {
    CellClass cell;
    CellClass & operator[](int) { return cell; }
} Map;
struct CargoStub {
    int count = 0;
    int How_Many() const { return count; }
    bool Is_Something_Attached() const { return count != 0; }
    AbstractClass * Attached_Object() const { return nullptr; }
};
struct AircraftType {
    int MaxAmmo = 8;
    int DeployTime = 1;
    bool IsAirportBound = false;
    bool IsCarryall = false;
    int Max_Passengers() const { return 4; }
    bool Has_Room(CargoStub const & cargo, TechnoTypeClass const * candidate) const
    {
        return candidate && cargo.How_Many() < Max_Passengers();
    }
};
struct DoorStub { void Open_Door(int) {} void Close_Door(int) {} };
struct HouseStub { bool Is_Ally(RadioClass *) const { return true; } };
class AircraftClass : public FootClass {
    using BASECLASS = FootClass;
public:
    AircraftType type;
    AircraftType * Class = &type;
    CargoStub Cargo;
    DoorStub Door;
    HouseStub house;
    HouseStub * House = &house;
    void * Airstrike = nullptr;
    AbstractClass * TarCom = nullptr;
    int Ammo = 0;
    RadioMessageType Receive_Message(RadioClass *, RadioMessageType, RadioMessageParam &) override;
    bool Counts_As_Civ_Evac(RadioClass *) const { return false; }
    AbstractClass * Good_LZ() { return &Map.cell; }
    CellClass * Get_Cell_Ptr() { return &Map.cell; }
};

#include "radio_message_bodies.inc"

class Probe : public TechnoClass {
public:
    RadioMessageParam seen = 0;
    AbstractClass * reply = nullptr;
    RadioMessageType Receive_Message(RadioClass *, RadioMessageType, RadioMessageParam & p) override
    {
        seen = p;
        if (reply) p = reinterpret_cast<RadioMessageParam>(reply);
        return RADIO_ROGER;
    }
};

int main()
{
    auto * aircraft = new AircraftClass;
    auto * passenger = new FootClass;
    auto * destination = new CellClass;
    auto * sender = new TechnoClass;
    auto * probe = new Probe;
    auto * secondProbe = new Probe;
    for (const void * p : {static_cast<void *>(aircraft), static_cast<void *>(passenger),
                          static_cast<void *>(destination), static_cast<void *>(probe)}) {
        CHECK(reinterpret_cast<uintptr_t>(p) > UINT32_MAX);
    }

    // Actual aircraft RADIO_DOCKING producer -> radio transport -> Foot receiver.
    aircraft->RadioLinks[0] = passenger;
    RadioMessageParam param = 0;
    ObjectClass * receiver = aircraft;
    aircraft->Cargo.count = aircraft->Class->Max_Passengers();
    CHECK(receiver->Receive_Message(passenger, RADIO_CAN_LOAD, param) == RADIO_NEGATIVE);
    aircraft->Cargo.count = 0;
    CHECK(receiver->Receive_Message(passenger, RADIO_CAN_LOAD, param) == RADIO_ROGER);
    CHECK(receiver->Receive_Message(passenger, RADIO_DOCKING, param) == RADIO_ROGER);
    CHECK(passenger->NavCom == aircraft);
    CHECK(param == reinterpret_cast<RadioMessageParam>(aircraft));

    // Actual Foot RADIO_NEED_TO_MOVE replies with its high navigation address.
    passenger->NavCom = destination;
    param = 0;
    CHECK(sender->Transmit_Message(RADIO_NEED_TO_MOVE, param, passenger) == RADIO_ROGER);
    CHECK(reinterpret_cast<AbstractClass *>(param) == destination);
    CHECK(reinterpret_cast<AbstractClass *>(param)->Center_Coord() == 1);

    // Actual Aircraft RADIO_MOVE_HERE consumes the complete high destination.
    param = reinterpret_cast<RadioMessageParam>(destination);
    CHECK(sender->Transmit_Message(RADIO_MOVE_HERE, param, aircraft) == RADIO_ROGER);
    CHECK(aircraft->NavCom == destination);

    // Scalar payloads remain signed and replies use the same reference.
    for (RadioMessageParam value : {RadioMessageParam{-1}, RadioMessageParam{37}}) {
        param = value;
        CHECK(sender->Transmit_Message(RADIO_PREPARED, param, probe) == RADIO_ROGER);
        CHECK(probe->seen == value && param == value);
    }

    // Default-recipient explicit parameters, both no-payload overloads and broadcast.
    sender->RadioLinks[0] = probe;
    probe->reply = destination;
    param = -1;
    CHECK(sender->Transmit_Message(RADIO_PREPARED, param) == RADIO_ROGER);
    CHECK(param == reinterpret_cast<RadioMessageParam>(destination));
    LParam = -73;
    CHECK(sender->Transmit_Message(RADIO_PREPARED, probe) == RADIO_ROGER);
    CHECK(probe->seen == -73 && LParam == -73);
    CHECK(sender->Transmit_Message(RADIO_PREPARED) == RADIO_ROGER);
    CHECK(probe->seen == -73 && LParam == -73);
    sender->RadioLinks.push_back(secondProbe);
    sender->SendToEachLink(RADIO_NEED_TO_MOVE);
    CHECK(secondProbe->seen == reinterpret_cast<RadioMessageParam>(destination));
    CHECK(LParam == -73);
    CHECK(sender->Transmit_Message(RADIO_NEED_TO_MOVE, passenger) == RADIO_ROGER);
    CHECK(LParam == -73 && passenger->NavCom == destination);
    sender->RadioLinks[0] = nullptr;
    CHECK(sender->Transmit_Message(RADIO_PREPARED) == RADIO_STATIC);

    std::printf("PASS: production radio/Aircraft/Foot bodies, high objects %p / %p / %p; scalar, reply, overload and broadcast checks\n",
                static_cast<void *>(aircraft), static_cast<void *>(passenger), static_cast<void *>(destination));
    delete secondProbe;
    delete probe;
    delete sender;
    delete destination;
    delete passenger;
    delete aircraft;
}
