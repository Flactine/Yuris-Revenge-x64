// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckAnimationWatches(HouseClass& owner)
{
    const auto before = std::array{Buildings.Count(), Anims.Count(), ParticleSystems.Count(),
        SuperWeapons.Count(), Parasites.Count(), AnimPtrTracker.Count()};
    {
        BuildingTypeClass type("E11WATCH");
        type.MaxStrength = 100;
        AnimClass art, other, nested;
        art.IsBuildingAnim = true;
        std::vector<int> calls;
        struct Site final : BuildingClass {
            std::vector<int>& calls;
            int index;
            SuperClass* cancel{};
            SuperClass* late{};
            AnimClass* nested{};
            Site(BuildingTypeClass& t, HouseClass& h, std::vector<int>& trace, int id)
                : BuildingClass(&t, &h), calls(trace), index(id) {}
            void Detach(const AbstractClass* target, bool all) override {
                if (target && target->RTTI == RTTI_ANIM) {
                    calls.push_back(index);
                    if (cancel) {
                        cancel->Animation = nullptr;
                        late->Animation = static_cast<AnimClass*>(const_cast<AbstractClass*>(target));
                        ObjectLinks::Dispatch(nested, true);
                    }
                }
                BuildingClass::Detach(target, all);
            }
        };
        struct Watcher final : SuperClass {
            std::vector<int>& calls;
            int index;
            Watcher(std::vector<int>& trace, int id) : calls(trace), index(id) {}
            void Detach(const AbstractClass* target, bool all) override {
                if (target && target->RTTI == RTTI_ANIM) calls.push_back(index);
                SuperClass::Detach(target, all);
            }
        };
        Watcher last(calls, 3), cancelled(calls, 4), late(calls, 5);
        Site first(type, owner, calls, 1), second(type, owner, calls, 2), idle(type, owner, calls, 6);
        Site regular(type, owner, calls, 0);
        // A late-created ordinary endpoint still precedes all animation slots.
        // Super registrations rank by the subscription, not the constructor.
        last.Animation = &art;
        first.Anims[BANIM_IDLE] = &art;
        first.Anims[BANIM_ACTIVE_TWO] = &art;
        first.DamageFireAnims[2] = &art;
        first.DamageFireAnims[7] = &art;
        first.PsiWarnAnim = &art;
        second.MindControlRingAnim = &art;
        second.DeployAnim = &art;
        second.EMPAnim = &art;
        second.BehindAnim = &art;
        second.DrainAnim = &art;
        second.SquadMarker = &art;
        second.Parachute = &art;
        regular.AnimToTrack = &art;
        Check(!ObjectLinks::Dispatch(&other, true) && calls.empty() &&
            AnimPtrTracker.Count() == before.back(), "E11 no global building notification on unrelated animation");
        Check(ObjectLinks::Dispatch(&art, true) == 4 && calls == std::vector<int>{0, 1, 2, 3} &&
            !regular.AnimToTrack && !first.Anims[BANIM_IDLE] && !first.Anims[BANIM_ACTIVE_TWO] &&
            !first.DamageFireAnims[2] && !first.DamageFireAnims[7] && !first.PsiWarnAnim &&
            !second.MindControlRingAnim && !second.DeployAnim && !second.EMPAnim &&
            !second.DrainAnim && !second.BehindAnim && !second.SquadMarker && !second.Parachute &&
            !last.Animation && last.AnimationGotInvalid && !ObjectLinks::Dispatch(&art, true),
            "E11 ordinary endpoints precede ordered animation subscribers and aliases expire once");
        last.DetachAnimation();
        calls.clear();
        first.AnimToTrack = &art;
        first.Anims[BANIM_IDLE] = &art;
        first.DamageFireAnims[0] = &other;
        first.DamageFireAnims[0] = &art;
        first.Anims[BANIM_IDLE] = nullptr;
        Check(!last.AnimationGotInvalid && !ObjectLinks::Dispatch(&other, true) &&
            ObjectLinks::Dispatch(&art, true) == 1 && !first.DamageFireAnims[0] &&
            !first.AnimToTrack && calls == std::vector<int>{1},
            "E11 replacement and ordinary link overlap do not duplicate the building callback");
        calls.clear();
        first.DamageFireAnims[0] = &art;
        second.DamageFireAnims[0] = &nested;
        first.cancel = &cancelled;
        first.late = &late;
        first.nested = &nested;
        cancelled.Animation = &art;
        last.Animation = &art;
        Check(ObjectLinks::Dispatch(&art, true) == 2 && calls == std::vector<int>{1, 2, 3} &&
            !cancelled.AnimationGotInvalid && late.Animation == &art && !second.DamageFireAnims[0],
            "E11 nested animation exit keeps prior order, skips cancellation and defers a new watcher");
        first.cancel = nullptr;
        Check(ObjectLinks::Dispatch(&art, true) == 1 && late.AnimationGotInvalid && calls.back() == 5,
            "E11 deferred animation watcher is reachable in the next pass");
        {
            ParasiteClass grapple;
            grapple.GrappleAnim = &other;
            grapple.GrappleAnim = &art;
            Check(!ObjectLinks::Dispatch(&other, true) && ObjectLinks::Dispatch(&art, true) == 1 &&
                !grapple.GrappleAnim && grapple.GrappleAnimGotInvalid,
                "E11 grapple replacement releases the old watch and preserves invalidation state");
            grapple.Clear_Grapple();
            Check(!grapple.GrappleAnimGotInvalid, "E11 grapple reset consumes animation invalidation");
        }
        calls.clear();
        auto* single = new AnimClass;
        first.PsiWarnAnim = single;
        first.DamageFireAnims[1] = single;
        delete single;
        Check(!first.PsiWarnAnim && !first.DamageFireAnims[1] && calls == std::vector<int>{1},
            "E11 direct deletion only notifies the actual warning and damage fire subscriber");
        first.DamageFireAnims[5] = &other;
        // Reuse the real load registration boundaries, keeping existing live
        // registrations of the other receivers distinct from the pending image.
        {
            SwizzleLoadScope scope;
            ObjectLinks::Restoring(&first);
            first.YR_RAW_LINK(DamageFireAnims)[5] = &nested;
            first.YR_RAW_LINK(Anims)[BANIM_IDLE] = &nested;
            Check(!ObjectLinks::Dispatch(&other, true) && !ObjectLinks::Dispatch(&nested, true),
                "E11 pending building art does not observe either pre-fixup address");
            Check(SUCCEEDED(Swizzler.Reset()) && ObjectLinks::Dispatch(&nested, true) == 1 &&
                !first.DamageFireAnims[5] && !first.Anims[BANIM_IDLE],
                "E11 building slots are restored once after pointer fixups");
        }
    }
    Check(before == std::array{Buildings.Count(), Anims.Count(), ParticleSystems.Count(),
        SuperWeapons.Count(), Parasites.Count(), AnimPtrTracker.Count()},
        "E11 animation observers retire without retained owners or global subscriptions");
}

template<class T, class Bind, class Match>
static void CheckRestoredAnimationWatch(Bind bind, Match match)
{
    AnimClass original, relocated, previous;
    StreamFixture image;
    {
        T source;
        bind(source, &original);
        Check(SUCCEEDED(source.Save(&image, FALSE)), "E11 animation watcher saves its registered slot");
        bind(source, nullptr);
    }
    for (bool resolve : {true, false}) {
        T copy;
        bind(copy, &previous);
        SwizzleLoadScope scope;
        const bool read = SUCCEEDED(image.Seek({}, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(copy.Load(&image));
        Check(read && ObjectLinks::Unresolved(&copy) && !ObjectLinks::Dispatch(&previous, true) &&
            !ObjectLinks::Dispatch(&original, true), "E11 in-place load retires old watch before fixups");
        if (resolve)
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&original), &relocated);
        const auto result = Swizzler.Reset();
        if (resolve) {
            Check(SUCCEEDED(result) && match(copy, &relocated, false) && !ObjectLinks::Dispatch(&original, true) &&
                ObjectLinks::Dispatch(&relocated, true) == 1 && match(copy, nullptr, true) &&
                !ObjectLinks::Dispatch(&relocated, true), "E11 restored watcher binds only the relocated animation");
        } else {
            Check(FAILED(result) && !ObjectLinks::Dispatch(&original, true) &&
                !ObjectLinks::Dispatch(&relocated, true), "E11 failed fixup never publishes an animation token");
        }
    }
}

static void CheckStandaloneAnimationWatches()
{
    CheckRestoredAnimationWatch<SuperClass>(
        [](SuperClass& s, AnimClass* a) { s.Animation = a; },
        [](const SuperClass& s, AnimClass* a, bool invalid) { return s.Animation == a && s.AnimationGotInvalid == invalid; });
    CheckRestoredAnimationWatch<ParasiteClass>(
        [](ParasiteClass& p, AnimClass* a) { p.GrappleAnim = a; },
        [](const ParasiteClass& p, AnimClass* a, bool invalid) { return p.GrappleAnim == a && p.GrappleAnimGotInvalid == invalid; });
}
