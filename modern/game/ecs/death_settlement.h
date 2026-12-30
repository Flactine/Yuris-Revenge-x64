// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {
// The native damage path, an explicit house kill and a transfer of ownership
// share loss accounting, but have different event and reward contracts.
struct DeathSettlement {
    enum class Path { Registered, House, Capture };
    enum class Kind { Other, Aircraft, Infantry, Vehicle, Building };

    struct Tally {
        bool score;
        bool loss;
        bool kill;
        bool radar;
    };

    static constexpr Tally Counts(Path path,Kind kind,bool credited,bool dontScore,
                                  bool insignificant,bool hurt) {
        // Record_The_Kill historically suppresses only the per-type kill
        // for DontScore. RegisterDestruction suppresses the whole score block.
        if (path!=Path::House && dontScore) return {};
        const bool listed=kind!=Kind::Other && (kind!=Kind::Building || !insignificant);
        return {credited,listed && (kind!=Kind::Building || hurt),
                listed && credited && !dontScore,listed};
    }

    static constexpr int Points(int cost,bool allied,bool veteran,bool elite) {
        // Preserve native 32-bit point arithmetic even for large mod costs.
        return allied ? 0 : int(unsigned(cost)*(veteran ? 2u : elite ? 3u : 1u));
    }

    template<class Runtime>
    static void Resolve(Runtime& target,Path path) {
        // Claim before *any* map action, including the vehicle-only prefix.
        if (!target.Claim(path)) return;
        const bool capture=path==Path::Capture;
        const bool early=path!=Path::House && target.Vehicle();
        auto signal=[&](auto event) {
            return !target.Tagged() || target.Spring(event);
        };
        auto destroyed=[&] {
            return (!target.Sourced() || signal(Runtime::Destroyed)) &&
                signal(Runtime::DestroyedAny) && signal(Runtime::DestroyedAnyX);
        };
        if (early && target.Tagged() && !target.Inherits() && !destroyed()) return;

        if (!capture) target.Confirm();
        target.ForgetClaims();
        if (!capture && !target.Expire()) return;
        target.Report(path);
        if (target.Attacker()) target.Reward();

        const int price=target.Cost();
        if (target.Tagged()) {
            if (target.Sourced() && !signal(Runtime::Attacked)) return;
            if (target.Sourced() && !signal(Runtime::Discovered)) return;
            if (!early && !destroyed()) return;
        }
        if (!capture) target.Drop();

        const auto counts=target.Counts(path);
        if (counts.score) {
            const bool allied=target.Allied();
            const int value=Points(price,allied,target.Veteran(),target.Elite());
            if (target.Attacker()) target.Experience(value,allied);
            target.Score(value);
        }
        if (counts.loss) target.Loss();
        if (counts.kill) target.Kill();
        if (counts.radar) target.Radar();
    }
};
}
