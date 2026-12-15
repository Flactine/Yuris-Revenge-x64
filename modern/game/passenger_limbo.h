// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class AbstractClass;

namespace YR::Game {
// Boarding still needs the normal full detach for orders, radio and team
// membership. Only delayed credit follows the living passenger. Transporter
// is assigned after Limbo and remains set during later cargo destruction.
class PassengerLimbo {
    inline static thread_local const AbstractClass* current{};
    const AbstractClass* previous;

    explicit PassengerLimbo(const AbstractClass* passenger) : previous(current) { current = passenger; }
    ~PassengerLimbo() { current = previous; }

public:
    template<class Passenger>
    static bool Enter(Passenger& passenger)
    {
        PassengerLimbo scope(&passenger);
        return passenger.Limbo();
    }

    static bool Boarding(const AbstractClass* source) { return current && current == source; }
};
}
