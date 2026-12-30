// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckTagLinks()
{
    // Borrow the native mobile fixture's type/owner without a COM locomotor
    // or ownership count. Each override counts delivery, not just mutations.
    struct Mobile final : UnitClass {
        int calls=0;
        bool lastAll=true, reenter=false;
        Mobile(UnitTypeClass& type, HouseClass& owner) { Class=&type; House=&owner; }
        ~Mobile() override {
            Attach_Tag(nullptr);
            IsInLimbo=true; Class=nullptr; House=nullptr;
        }
        void Detach(AbstractClass const* target, bool all) override {
            const bool tag=target->RTTI==RTTI_TAG;
            if (tag) { ++calls; lastAll=all; }
            UnitClass::Detach(target,all);
            // Remove this edge before nesting: the remaining receivers must
            // be reached once by the inner pass, then skipped by the caller.
            if (tag && reenter) {
                reenter=false;
                Detach_This_From_All(target,all);
            }
        }
    };
    struct Team final : TeamClass {
        int calls=0;
        bool lastAll=true;
        explicit Team(HouseClass& owner) : TeamClass(nullptr,&owner) {}
        ~Team() override { Tag=nullptr; }
        void Detach(AbstractClass const* target, bool all) override {
            if (target->RTTI==RTTI_TAG) { ++calls; lastAll=all; }
            TeamClass::Detach(target,all);
        }
    };
    struct House final : HouseClass {
        int calls=0;
        bool lastAll=true;
        explicit House(HouseTypeClass& type) : HouseClass(&type) {}
        ~House() override { HouseTags.Clear(); }
        void Detach(AbstractClass const* target, bool all) override {
            if (target->RTTI==RTTI_TAG) { ++calls; lastAll=all; }
            HouseClass::Detach(target,all);
        }
    };
    const int objects=Objects.Count(), units=Units.Count(), tags=Tags.Count(),
        teams=Teams.Count(), houses=Houses.Count(), pending=ObjectsToDelete.Count();
    {
        HouseTypeClass country("E12LINKOWN");
        UnitTypeClass type("E12LINKUNIT");
        House owner(country), other(country), unrelatedHouse(country);
        Mobile first(type,owner), second(type,owner), unrelated(type,owner);
        Team team(owner), unrelatedTeam(owner);
        const auto reset=[&] {
            first.calls=second.calls=unrelated.calls=0;
            team.calls=unrelatedTeam.calls=0;
            owner.calls=other.calls=unrelatedHouse.calls=0;
        };
        const auto unrelatedQuiet=[&] {
            return unrelated.calls==0 && unrelatedTeam.calls==0 && unrelatedHouse.calls==0;
        };
        {
            TagClass a(nullptr), b(nullptr);
            Check(first.Attach_Tag(&a) && first.Attach_Tag(&a) && a.AttachCount==1,
                "E12 reattaching the same object tag retains one native attachment");
            Check(first.Attach_Tag(&b) && a.AttachCount==0 && b.AttachCount==1,
                "E12 object tag rebinding transfers its native attachment count");
            Detach_This_From_All(&a,false);
            Check(first.calls==0 && first.Tag==&b && unrelatedQuiet(),
                "E12 a former object tag and unrelated receivers receive no notification");
            Check(!first.Attach_Tag(nullptr) && b.AttachCount==0 && !first.Tag,
                "E12 clearing an object tag keeps the native false result and count");
            Detach_This_From_All(&b,true);
            Check(first.calls==0 && unrelatedQuiet(),
                "E12 explicitly cleared object tags leave no incoming notification edge");

            first.Attach_Tag(&a); second.Attach_Tag(&a); team.Tag=&a;
            owner.HouseTags.Add(&a); owner.HouseTags.Add(&b); owner.HouseTags.Add(&a);
            other.HouseTags.Add(&b); other.HouseTags.Add(&a); other.HouseTags.Add(&a);
            Check(a.AttachCount==2 && b.AttachCount==0,
                "E12 team and duplicate house tag references do not increment AttachCount");
            reset();
            Detach_This_From_All(&a,false);
            Check(first.calls==1 && second.calls==1 && team.calls==1 &&
                owner.calls==1 && other.calls==1 && unrelatedQuiet() &&
                !first.lastAll && !second.lastAll && !team.lastAll &&
                !owner.lastAll && !other.lastAll && !first.Tag && !second.Tag && !team.Tag &&
                a.AttachCount==0 && owner.HouseTags.Count()==1 && owner.HouseTags[0]==&b &&
                other.HouseTags.Count()==1 && other.HouseTags[0]==&b,
                "E12 temporary tag removal reaches each linked receiver once and clears all duplicates");

            first.Attach_Tag(&a); second.Attach_Tag(&a); team.Tag=&a;
            owner.HouseTags.Add(&a); other.HouseTags.Add(&a);
            reset();
            Detach_This_From_All(&a,true);
            Check(first.calls==1 && second.calls==1 && team.calls==1 &&
                owner.calls==1 && other.calls==1 && unrelatedQuiet() &&
                first.lastAll && second.lastAll && team.lastAll && owner.lastAll && other.lastAll &&
                !first.Tag && !second.Tag && !team.Tag && a.AttachCount==0 &&
                owner.HouseTags.Count()==1 && owner.HouseTags[0]==&b &&
                other.HouseTags.Count()==1 && other.HouseTags[0]==&b,
                "E12 permanent tag removal preserves unrelated house tags and native attachment counts");

            // Removing one duplicate must retain the house's incoming edge.
            owner.HouseTags.Add(&a); owner.HouseTags.Add(&a);
            Check(owner.HouseTags.Delete_Index(1),"E12 house fixture removes one duplicate tag slot");
            team.Tag=&a; team.Tag=&b;
            reset();
            Detach_This_From_All(&a,true);
            Check(owner.calls==1 && other.calls==0 && team.calls==0 && first.calls==0 &&
                second.calls==0 && unrelatedQuiet() && team.Tag==&b &&
                owner.HouseTags.Count()==1 && owner.HouseTags[0]==&b,
                "E12 deleting one duplicate retains its edge while team rebinding retires the old tag");
            team.Tag=nullptr;
            owner.HouseTags.Clear(); other.HouseTags.Clear();
            reset();
            Detach_This_From_All(&b,false);
            Check(owner.calls==0 && other.calls==0 && team.calls==0 && first.calls==0 &&
                second.calls==0 && unrelatedQuiet() && owner.HouseTags.Count()==0 &&
                other.HouseTags.Count()==0 && b.AttachCount==0,
                "E12 clearing house lists and a team tag retires their final subscriptions");
        }
        {
            // Use a real TagClass lifetime. Nested invalidation must not
            // redeliver edges already handled by its caller.
            alignas(TagClass) unsigned char storage[sizeof(TagClass)];
            auto* tag=new (static_cast<void*>(storage)) TagClass(nullptr);
            first.Attach_Tag(tag); second.Attach_Tag(tag); team.Tag=tag;
            owner.HouseTags.Add(tag); other.HouseTags.Add(tag);
            reset(); first.reenter=true;
            tag->~TagClass();
            Check(first.calls==1 && second.calls==1 && team.calls==1 && owner.calls==1 &&
                other.calls==1 && unrelatedQuiet() && !first.reenter && !first.Tag &&
                !second.Tag && !team.Tag && !owner.HouseTags.Count() && !other.HouseTags.Count(),
                "E12 tag destruction visits each receiver once despite nested invalidation");

            tag=new (static_cast<void*>(storage)) TagClass(nullptr);
            reset();
            Detach_This_From_All(tag,false);
            Check(first.calls==0 && second.calls==0 && team.calls==0 && owner.calls==0 &&
                other.calls==0 && unrelatedQuiet() && tag->AttachCount==0,
                "E12 a new tag at the retired address inherits no old subscriptions");
            second.Attach_Tag(tag);
            Detach_This_From_All(tag,true);
            Check(first.calls==0 && second.calls==1 && team.calls==0 && owner.calls==0 &&
                other.calls==0 && unrelatedQuiet() && !second.Tag && tag->AttachCount==0,
                "E12 a reused tag address accepts only freshly attached receivers");
            tag->~TagClass();
        }
    }
    Check(Objects.Count()==objects && Units.Count()==units && Tags.Count()==tags &&
        Teams.Count()==teams && Houses.Count()==houses && ObjectsToDelete.Count()==pending,
        "E12 tag link fixtures restore native object registries and deferred deletion queue");
}
