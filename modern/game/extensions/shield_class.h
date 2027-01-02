// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Phobos-Recya 314a8b2, src/New/Entity/ShieldClass.{h,cpp}
// and YRpp-Mix 240f599, Timer.h. The engine saves TechnoClass inline.
// No constructors or pointers in the saved state (NoInit restores it in place).
#pragma once
#include <algorithm>
#include <climits>
#include <cmath>
#include <type_traits>
#include <xmmintrin.h>
extern int Frame;
namespace GameExtensions::Shield
{
inline int Truncate(double x)
{
    if (std::isnan(x))
        return 0;
    return x >= INT_MAX ? INT_MAX : x <= INT_MIN ? INT_MIN : int(x);
}

// Mix evaluates GetHealthRatio and each WH rate ratio with nearest
// rounding before the integer cast. The host uses toward-zero. Isolate
// just these two operations on replacement or rate changes, never an AI
// tick or a callback. Keep the two roundings even with /fp:fast.
inline int ScaleByRatio(int value, int numerator, int denominator)
{
    const unsigned saved = _mm_getcsr();
    if (saved & _MM_ROUND_MASK)
        _mm_setcsr(saved & ~_MM_ROUND_MASK);
    const volatile double ratio = double(numerator) / denominator;
    const volatile double scaled = value * ratio;
    if (saved & _MM_ROUND_MASK)
        _mm_setcsr(saved);
    return Truncate(scaled);
}

// CurrentTime is the native simulation frame. In particular Resume() of
// a stopped timer starts it with zero left, so Completed() is already true.
struct CDTimerClass
{
    int StartTime, TimeLeft;

    void Start(int duration)
    {
        this->StartTime = Frame;
        this->TimeLeft = duration;
    }

    void Stop()
    {
        this->StartTime = -1;
        this->TimeLeft = 0;
    }

    void Pause()
    {
        if (this->IsTicking())
        {
            this->TimeLeft = this->GetTimeLeft();
            this->StartTime = -1;
        }
    }

    void Resume()
    {
        if (!this->IsTicking())
        {
            this->StartTime = Frame;
        }
    }

    int GetTimeLeft() const
    {
        if (!this->IsTicking())
        {
            return this->TimeLeft;
        }

        auto passed = Frame - this->StartTime;
        auto left = this->TimeLeft - passed;

        return (left <= 0) ? 0 : left;
    }

    // returns whether a ticking timer has finished counting down.
    bool Completed() const { return this->IsTicking() && !this->HasTimeLeft(); }

    // Returns whether a delay is active or a timer is still counting down.
    // this is the 'opposite' of Completed() (meaning: incomplete / still busy)
    // and logically the same as !Expired() (meaning: blocked / delay in progress)
    bool InProgress() const { return this->IsTicking() && this->HasTimeLeft(); }

    // Returns whether a delay is inactive. same as !InProgress().
    bool Expired() const { return !this->IsTicking() || !this->HasTimeLeft(); }

    // Sometimes I want to know if the timer has ever started
    bool HasStarted() const { return this->IsTicking() || this->HasTimeLeft(); }

    // Returns whether or not the timer is currently ticking (started but not stopped or paused),
    // regardless of if there is time left or not.
    bool IsTicking() const { return this->StartTime != -1; }

    // Returns whether or not the timer has time left.
    bool HasTimeLeft() const { return this->GetTimeLeft() > 0; }
};

// Bound once from the public policy. Older V1 rules already use points.
struct ShieldTypeClass
{
    int Strength;
    double SelfHealing, Respawn;
    int SelfHealing_Rate, Respawn_Rate;
    int SelfHealing_RestartInCombatDelay, Respawn_RestartInCombatDelay;
    bool SelfHealing_RestartInCombat, Respawn_RestartInCombat;
    bool Powered, HasEnabledBy, AbsorbOverDamage, AbsolutePoints;
};

struct ShieldClass
{
    int HP, LastBreakFrame;
    unsigned identity;
    unsigned char Online, Temporal, Attached, IsSelfHealingEnabled;
    double LastTechnoHealthRatio;
    double SelfHealing_Warhead;
    int SelfHealing_Rate_Warhead;
    int SelfHealing_RestartInCombat_Warhead;
    int SelfHealing_RestartInCombatDelay_Warhead;
    // Resolved once when a named shield is bound to its carrier.
    int InheritArmor;
    double Respawn_Warhead;
    int Respawn_Rate_Warhead;
    int Respawn_RestartInCombat_Warhead;
    int Respawn_RestartInCombatDelay_Warhead;
    // Stable IDs for the WH animation/weapon and its fallback type.
    int RespawnEffect, RespawnOrigin;
    struct Timers
    {
        CDTimerClass SelfHealing_CombatRestart;
        CDTimerClass SelfHealing;
        CDTimerClass SelfHealing_WHModifier;
        CDTimerClass Respawn_CombatRestart;
        CDTimerClass Respawn;
        CDTimerClass Respawn_WHModifier;

    } Timers;

    void Initialize(int hp = 0, unsigned key = 0)
    {
        *this = {};
        this->HP = hp;
        this->identity = key;
        this->LastBreakFrame = -1;
        this->Online = this->IsSelfHealingEnabled = true;
        this->SelfHealing_Rate_Warhead = this->Respawn_Rate_Warhead = -1;
        this->Timers.SelfHealing_CombatRestart.Stop();
        this->Timers.SelfHealing.Stop();
        this->Timers.SelfHealing_WHModifier.Stop();
        this->Timers.Respawn_CombatRestart.Stop();
        this->Timers.Respawn.Stop();
        this->Timers.Respawn_WHModifier.Stop();
    }
    // The V1 deadline is a projection for observers, never a seventh timer.
    int Deadline() const
    {
        const auto &t = (this->HP <= 0) ? this->Timers.Respawn : this->Timers.SelfHealing;
        // A zero-rate Start(0) is running and completes at StartTime.
        // Stop and Pause have StartTime == -1 and no projected deadline.
        return t.IsTicking() ? (std::min)(INT_MAX - t.StartTime, t.TimeLeft) + t.StartTime : 0;
    }
    void AI_Temporal()
    {
        if (!this->Temporal)
        {
            this->Temporal = true;

            const auto timer = (this->HP <= 0) ? &this->Timers.Respawn : &this->Timers.SelfHealing;
            timer->Pause();
        }
    }
    void OnlineCheck(bool isActive)
    {
        this->Online = isActive;
        if (!isActive)
        {
            const auto timer = (this->HP <= 0) ? &this->Timers.Respawn : &this->Timers.SelfHealing;
            timer->Pause();
        }
    }
    void EnabledByCheck(bool enabled)
    {
        this->IsSelfHealingEnabled = enabled;
        if (!this->IsSelfHealingEnabled)
        {
            const auto timer = (this->HP <= 0) ? &this->Timers.Respawn : &this->Timers.SelfHealing;
            timer->Pause();
        }
    }

    int GetPercentageAmount(const ShieldTypeClass *Type, double iStatus) const
    {
        if (Type->AbsolutePoints)
            return Truncate(iStatus);
        if (iStatus == 0)
            return 0;

        if (iStatus >= -1.0 && iStatus <= 1.0)
            return (int)std::round(Type->Strength * iStatus);

        return Truncate(std::trunc(iStatus));
    }

    template <class UpdateIdle> void SelfHealing(const ShieldTypeClass *Type, UpdateIdle update);
    void SelfHealing(const ShieldTypeClass *Type) { SelfHealing(Type, [] { return true; }); }
    void RespawnShield(const ShieldTypeClass *Type);
    void SetRespawn(const ShieldTypeClass *Type, int duration, double amount, int rate, bool restartInCombat,
                    int restartInCombatDelay, bool resetTimer, int effect, int origin);
    void SetRespawnRestartInCombat(const ShieldTypeClass *Type);
    void SetSelfHealing(const ShieldTypeClass *Type, int duration, double amount, int rate,
                        bool restartInCombat, int restartInCombatDelay, bool resetTimer);
    void SetSelfHealingRestartInCombat(const ShieldTypeClass *Type);
    void BreakShield(const ShieldTypeClass *Type)
    {
        this->HP = 0;
        auto const pType = Type;
        const bool hasModifier = this->Timers.Respawn_WHModifier.InProgress();

        // Start the timer here, RestartInCombat will be processed later on
        // regardless of RestartInCombat here since Resume won't take effect
        if (hasModifier ? this->Respawn_Warhead : pType->Respawn)
            this->Timers.Respawn.Start(hasModifier ? this->Respawn_Rate_Warhead : pType->Respawn_Rate);

        this->Timers.SelfHealing.Stop();
        this->LastBreakFrame = Frame;
    }

    // The host owns IdleAnim, tint and weapon dispatch. It revalidates the
    // native object after each dispatch before allowing this AI to continue.
    template <class Host, class UpdateIdle = decltype([] { return true; })>
    bool AI(const ShieldTypeClass *Type, bool isActive, bool supplied, Host &host, UpdateIdle update = {})
    {
        this->Temporal = false;
        this->OnlineCheck(isActive);
        this->EnabledByCheck(supplied);
        if (this->Online && this->IsSelfHealingEnabled)
        {
            // resume respawn/self heal timer if all conditions are satisfied
            // regardless of RestartInCombat here since Resume won't take effect
            const auto timer = (this->HP <= 0) ? &this->Timers.Respawn : &this->Timers.SelfHealing;

            if (timer->StartTime == -1)
                timer->Resume();

            if (this->HP <= 0)
            {
                this->RespawnShield(Type);
                if (this->HP > 0 && !host.Respawned())
                    return false;
            }
            if (this->HP > 0)
            {
                const int before = this->HP;
                bool alive = true;
                this->SelfHealing(Type, [&] { return alive = update(); });
                if (!alive)
                    return false;
                if (before != this->HP && !host.Healed())
                    return false;
            }
        }
        if (!host.Idle())
            return false;
        if (this->Timers.Respawn_WHModifier.Completed())
            this->Timers.Respawn_WHModifier.Stop();

        if (this->Timers.SelfHealing_WHModifier.Completed())
            this->Timers.SelfHealing_WHModifier.Stop();
        return true;
    }

    void ConvertCheck(const ShieldTypeClass *pOldType, const ShieldTypeClass *pNewType,
                      const ShieldClass *pOldShield, bool sameType)
    {
        // Sync properties of old shield. Just clone everything so Convert and DeploysInto have the same
        // behavior
        if (pOldShield)
        {
            this->HP = pOldShield->HP;
            this->Online = pOldShield->Online;
            this->Temporal = pOldShield->Temporal;
            this->Attached = pOldShield->Attached;
            this->IsSelfHealingEnabled = pOldShield->IsSelfHealingEnabled;
            this->LastBreakFrame = pOldShield->LastBreakFrame;
            this->LastTechnoHealthRatio = pOldShield->LastTechnoHealthRatio;

            // Start timer here and further tweak it based on old shield type later
            // In case it's paused, set TimerLeft manually
            if (pOldShield->Timers.Respawn.InProgress())
                this->Timers.Respawn.Start(pOldShield->Timers.Respawn.GetTimeLeft());
            else if (pOldShield->Timers.Respawn.HasStarted())
                this->Timers.Respawn.TimeLeft = pOldShield->Timers.Respawn.GetTimeLeft();

            if (pOldShield->Timers.Respawn_WHModifier.InProgress())
            {
                this->Respawn_Warhead = pOldShield->Respawn_Warhead;
                this->Respawn_Rate_Warhead = pOldShield->Respawn_Rate_Warhead;
                this->Respawn_RestartInCombat_Warhead = pOldShield->Respawn_RestartInCombat_Warhead;
                this->Respawn_RestartInCombatDelay_Warhead = pOldShield->Respawn_RestartInCombatDelay_Warhead;
                this->RespawnEffect = pOldShield->RespawnEffect;
                this->RespawnOrigin = pOldShield->RespawnOrigin;
                this->Timers.Respawn_WHModifier.Start(pOldShield->Timers.Respawn_WHModifier.GetTimeLeft());
            }

            if (pOldShield->Timers.Respawn_CombatRestart.InProgress())
                this->Timers.Respawn_CombatRestart.Start(
                    pOldShield->Timers.Respawn_CombatRestart.GetTimeLeft());

            // Start timer here and further tweak it based on old shield type later
            // In case it's paused, set TimerLeft manually
            if (pOldShield->Timers.SelfHealing.InProgress())
                this->Timers.SelfHealing.Start(pOldShield->Timers.SelfHealing.GetTimeLeft());
            else if (pOldShield->Timers.SelfHealing.HasStarted())
                this->Timers.SelfHealing.TimeLeft = pOldShield->Timers.SelfHealing.GetTimeLeft();

            if (pOldShield->Timers.SelfHealing_WHModifier.InProgress())
            {
                this->SelfHealing_Warhead = pOldShield->SelfHealing_Warhead;
                this->SelfHealing_Rate_Warhead = pOldShield->SelfHealing_Rate_Warhead;
                this->SelfHealing_RestartInCombat_Warhead = pOldShield->SelfHealing_RestartInCombat_Warhead;
                this->SelfHealing_RestartInCombatDelay_Warhead =
                    pOldShield->SelfHealing_RestartInCombatDelay_Warhead;
                this->Timers.SelfHealing_WHModifier.Start(
                    pOldShield->Timers.SelfHealing_WHModifier.GetTimeLeft());
            }

            if (pOldShield->Timers.SelfHealing_CombatRestart.InProgress())
                this->Timers.SelfHealing_CombatRestart.Start(
                    pOldShield->Timers.SelfHealing_CombatRestart.GetTimeLeft());
        }

        // Handle Powered
        if (!pNewType->Powered)
            this->Online = true;

        // Handle SelfHealing.EnabledBy
        if (!pNewType->HasEnabledBy)
            this->IsSelfHealingEnabled = true;

        // Calculation that's related to old shield type
        if (sameType)
            return;

        bool respawn = this->HP <= 0;

        if (!respawn)
        {
            this->HP = Truncate(std::round((double)this->HP * pNewType->Strength / pOldType->Strength));

            respawn = this->HP <= 0;
        }

        const auto timer = respawn ? &this->Timers.Respawn : &this->Timers.SelfHealing;
        const auto timerWHModifier =
            respawn ? &this->Timers.Respawn_WHModifier : &this->Timers.SelfHealing_WHModifier;

        // Reuse warhead modifier if active, otherwise reset it base on old shield type
        if (!timerWHModifier->InProgress())
        {
            // Bail out if can't respawn or self heal
            if (respawn ? pNewType->Respawn == 0.0 : pNewType->SelfHealing == 0.0)
            {
                timer->Stop();
                return;
            }

            const int newRate = respawn ? pNewType->Respawn_Rate : pNewType->SelfHealing_Rate;

            if (respawn ? pOldType->Respawn : pOldType->SelfHealing)
            {
                const int oldRate = respawn ? pOldType->Respawn_Rate : pOldType->SelfHealing_Rate;

                // Recalculate timer based on both old and new shield types
                if (oldRate > 0)
                    timer->TimeLeft = Truncate((double)timer->GetTimeLeft() * newRate / oldRate);
            }
            // Handle the case where old shield type doesn't have respawn or self heal
            else
            {
                const auto timerCombatRestart =
                    respawn ? &this->Timers.Respawn_CombatRestart : &this->Timers.SelfHealing_CombatRestart;

                // Restart the timer if it's not in combat status
                if (!timerCombatRestart->InProgress())
                    timer->Start(newRate);
            }
        }
    }

    // The host resolves native armor, target filters, and the WH overrides.
    // The returned value is nDamageLeft. Only nonnegative results replace
    // the receipt (Techno/Hooks.ReceiveDamage.cpp 192-206).
    int ReceiveDamage(const ShieldTypeClass *pType, int damage, int nDamage, double absorbPercent,
                      double passPercent, double armorMultiplier, double versus, double hullVersus, int minDmg,
                      int maxDmg, int &shieldDamage)
    {
        int &health = this->HP;
        if (health <= 0 || this->Temporal || !this->Online || damage == 0)
            return damage;
        shieldDamage = Truncate((double)nDamage * absorbPercent);
        // passthrough damage shouldn't be affected by shield armor
        const int healthDamage = Truncate((double)damage * passPercent);
        const int originalShieldDamage = shieldDamage;
        shieldDamage = (std::min)(maxDmg, (std::max)(minDmg, shieldDamage));
        if (shieldDamage > 0)
        {
            const int residueDamage = shieldDamage - health;
            if (residueDamage >= 0)
            {
                if (pType->AbsorbOverDamage)
                {
                    this->BreakShield(pType);
                    return healthDamage;
                }
                const int actualResidueDamage =
                    versus != 0.0 ? (std::max)(0, Truncate((double(originalShieldDamage) - health) *
                                                          armorMultiplier / versus))
                                 : 0;
                this->BreakShield(pType);
                return Truncate(double(actualResidueDamage) + healthDamage);
            }
            else
            {
                health = -residueDamage;

                return healthDamage;
            }
        }
        else if (shieldDamage < 0)
        {
            const int nLostHP = pType->Strength - health;

            if (!nLostHP)
            {
                int result = damage;

                if (result * hullVersus > 0)
                    result = 0;

                return result;
            }

            const auto nRemainLostHP = (long long)nLostHP + shieldDamage;

            if (nRemainLostHP < 0)
                health = pType->Strength;
            else
                health -= shieldDamage;

            return 0;
        }

        // else if (nDamage == 0)
        return healthDamage;
    }
};
static_assert(std::is_trivial_v<ShieldClass>);

template <class UpdateIdle> inline void ShieldClass::SelfHealing(const ShieldTypeClass *Type, UpdateIdle update)
{
    int &health = this->HP;

    if (health <= 0)
        return;

    const auto timerCombatRestart = &this->Timers.SelfHealing_CombatRestart;

    if (timerCombatRestart->InProgress())
        return;

    const auto pType = Type;
    const auto timerWHModifier = &this->Timers.SelfHealing_WHModifier;
    const bool hasModifier = timerWHModifier->InProgress();
    const int rate = hasModifier ? this->SelfHealing_Rate_Warhead : pType->SelfHealing_Rate;
    const auto timer = &this->Timers.SelfHealing;

    if (timerCombatRestart->Completed())
    {
        timer->Start(rate);
        timerCombatRestart->Stop();
    }

    if (timerWHModifier->Completed())
    {
        timerWHModifier->Stop();

        if (timer->HasStarted())
        {
            if (pType->SelfHealing)
            {
                timer->TimeLeft = this->SelfHealing_Rate_Warhead > 0
                    ? ScaleByRatio(timer->GetTimeLeft(), pType->SelfHealing_Rate, this->SelfHealing_Rate_Warhead)
                    : 0;
            }
            else
            {
                timer->Stop();
                return;
            }
        }
    }

    const int percentageAmount =
        this->GetPercentageAmount(Type, hasModifier ? this->SelfHealing_Warhead : pType->SelfHealing);

    if (percentageAmount != 0)
    {
        // failsafe, in case of timer ends in some edged cases
        if (timer->StartTime == -1 && (health < pType->Strength || percentageAmount < 0))
            timer->Start(rate);

        if (timer->Completed())
        {
            health = Truncate(double(health) + percentageAmount);
            if (!update())
                return;

            if (health > pType->Strength)
            {
                health = pType->Strength;
                timer->Stop();
            }
            else if (health <= 0)
            {
                this->BreakShield(Type);
            }
            else
            {
                timer->Start(rate);
            }
        }
    }
}

inline void ShieldClass::RespawnShield(const ShieldTypeClass *Type)
{
    int &health = this->HP;

    if (health > 0)
        return;

    const auto timerCombatRestart = &this->Timers.Respawn_CombatRestart;

    if (timerCombatRestart->InProgress())
        return;

    const auto pType = Type;
    const auto timerWHModifier = &this->Timers.Respawn_WHModifier;
    const bool hasModifier = timerWHModifier->InProgress();
    const int rate = hasModifier ? this->Respawn_Rate_Warhead : pType->Respawn_Rate;
    const auto timer = &this->Timers.Respawn;

    if (timerCombatRestart->Completed())
    {
        timer->Start(rate);
        timerCombatRestart->Stop();
    }

    if (timerWHModifier->Completed())
    {
        timerWHModifier->Stop();

        if (timer->HasStarted())
        {
            if (pType->Respawn)
            {
                timer->TimeLeft = this->Respawn_Rate_Warhead > 0
                    ? ScaleByRatio(timer->GetTimeLeft(), pType->Respawn_Rate, this->Respawn_Rate_Warhead)
                    : 0;
            }
            else
            {
                timer->Stop();
                return;
            }
        }
    }

    const int percentageAmount =
        this->GetPercentageAmount(Type, hasModifier ? this->Respawn_Warhead : pType->Respawn);

    if (percentageAmount > 0)
    {
        // failsafe, in case of timer ends in some edged cases
        if (timer->StartTime == -1)
            timer->Start(rate);

        if (timer->Completed())
        {
            timer->Stop();
            health = percentageAmount;
        }
    }
}

inline void ShieldClass::SetRespawn(const ShieldTypeClass *Type, int duration, double amount, int rate,
                                    bool restartInCombat, int restartInCombatDelay, bool resetTimer, int effect,
                                    int origin)
{
    const auto timerWHModifier = &this->Timers.Respawn_WHModifier;
    const auto timerCombatRestart = &this->Timers.Respawn_CombatRestart;
    const auto pType = Type;
    const int oldRate = this->Respawn_Rate_Warhead >= 0 ? this->Respawn_Rate_Warhead : pType->Respawn_Rate;

    if (duration > 0)
    {
        this->Respawn_Warhead = amount;
        this->Respawn_Rate_Warhead = rate >= 0 ? rate : pType->Respawn_Rate;
        this->Respawn_RestartInCombat_Warhead = restartInCombat;
        this->Respawn_RestartInCombatDelay_Warhead =
            restartInCombatDelay >= 0 ? restartInCombatDelay : pType->Respawn_RestartInCombatDelay;
        this->RespawnEffect = effect;
        this->RespawnOrigin = origin;
        timerWHModifier->Start(duration);
    }

    if (this->HP > 0)
        return;

    const auto timer = &this->Timers.Respawn;

    if (resetTimer)
    {
        if (!timerCombatRestart->InProgress())
            timer->Start(this->Respawn_Rate_Warhead >= 0 ? this->Respawn_Rate_Warhead : pType->Respawn_Rate);
    }
    else if (duration > 0 && this->Respawn_Rate_Warhead != oldRate && timer->HasStarted())
    {
        const int remaining = timer->GetTimeLeft();
        timer->TimeLeft = oldRate > 0
            ? ScaleByRatio(remaining, this->Respawn_Rate_Warhead, oldRate)
            : remaining;
    }
}

inline void ShieldClass::SetRespawnRestartInCombat(const ShieldTypeClass *Type)
{
    const auto pType = Type;
    const bool whModifiersApplied = this->Timers.Respawn_WHModifier.InProgress();

    if (whModifiersApplied ? this->Respawn_RestartInCombat_Warhead : pType->Respawn_RestartInCombat)
    {
        const int delay = whModifiersApplied ? this->Respawn_RestartInCombatDelay_Warhead
                                             : pType->Respawn_RestartInCombatDelay;

        if (delay > 0)
        {
            this->Timers.Respawn_CombatRestart.Start(delay);
            this->Timers.Respawn.Stop();
        }
        else if (this->HP <= 0)
        {
            if (const int rate = whModifiersApplied ? this->Respawn_Rate_Warhead : pType->Respawn_Rate)
                this->Timers.Respawn.Start(rate); // when attacked, restart the timer
        }
    }
}

inline void ShieldClass::SetSelfHealing(const ShieldTypeClass *Type, int duration, double amount, int rate,
                                        bool restartInCombat, int restartInCombatDelay, bool resetTimer)
{
    const auto pType = Type;
    const auto timer = &this->Timers.SelfHealing;
    const auto timerWHModifier = &this->Timers.SelfHealing_WHModifier;
    const auto timerCombatRestart = &this->Timers.SelfHealing_CombatRestart;
    const int oldRate =
        this->SelfHealing_Rate_Warhead >= 0 ? this->SelfHealing_Rate_Warhead : pType->SelfHealing_Rate;

    if (duration > 0)
    {
        this->SelfHealing_Warhead = amount;
        this->SelfHealing_Rate_Warhead = rate >= 0 ? rate : pType->SelfHealing_Rate;
        this->SelfHealing_RestartInCombat_Warhead = restartInCombat;
        this->SelfHealing_RestartInCombatDelay_Warhead =
            restartInCombatDelay >= 0 ? restartInCombatDelay : pType->SelfHealing_RestartInCombatDelay;
        timerWHModifier->Start(duration);
    }

    if (this->HP <= 0)
        return;

    if (resetTimer)
    {
        if (!timerCombatRestart->InProgress())
            timer->Start(this->SelfHealing_Rate_Warhead >= 0 ? this->SelfHealing_Rate_Warhead
                                                             : pType->SelfHealing_Rate);
    }
    else if (duration > 0 && this->SelfHealing_Rate_Warhead != oldRate && timer->HasStarted())
    {
        const int remaining = timer->GetTimeLeft();
        timer->TimeLeft = oldRate > 0
            ? ScaleByRatio(remaining, this->SelfHealing_Rate_Warhead, oldRate)
            : remaining;
    }
}

inline void ShieldClass::SetSelfHealingRestartInCombat(const ShieldTypeClass *Type)
{
    const auto pType = Type;
    const bool whModifiersApplied = this->Timers.SelfHealing_WHModifier.InProgress();

    if (whModifiersApplied ? this->SelfHealing_RestartInCombat_Warhead : pType->SelfHealing_RestartInCombat)
    {
        const int delay = whModifiersApplied ? this->SelfHealing_RestartInCombatDelay_Warhead
                                             : pType->SelfHealing_RestartInCombatDelay;

        if (delay > 0)
        {
            this->Timers.SelfHealing_CombatRestart.Start(delay);
            this->Timers.SelfHealing.Stop();
        }
        else if (this->HP > 0)
        {
            if (const int rate = whModifiersApplied ? this->SelfHealing_Rate_Warhead : pType->SelfHealing_Rate)
                this->Timers.SelfHealing.Start(rate); // when attacked, restart the timer
        }
    }
}
} // namespace GameExtensions::Shield
