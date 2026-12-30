// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckTriggerLinks()
{
    struct Tag final : TagClass {
        int calls=0, typeCalls=0;
        explicit Tag(TagTypeClass& type) : TagClass(&type) {}
        void Detach(AbstractClass const* target, bool all) override {
            if (target->RTTI==RTTI_TRIGGER) ++calls;
            if (target->RTTI==RTTI_TRIGGERTYPE) ++typeCalls;
            TagClass::Detach(target,all);
        }
    };
    struct Runtime final : TriggerClass {
        int calls=0, typeCalls=0;
        explicit Runtime(TriggerTypeClass& type) : TriggerClass(&type) {}
        void Detach(AbstractClass const* target, bool all) override {
            if (target->RTTI==RTTI_TRIGGER) ++calls;
            if (target->RTTI==RTTI_TRIGGERTYPE) ++typeCalls;
            TriggerClass::Detach(target,all);
        }
    };
    const int tags=Tags.Count(), triggers=Triggers.Count(), tagTypes=TagTypes.Count(),
        triggerTypes=TriggerTypes.Count(), pending=ObjectsToDelete.Count();
    {
        // A real, non-null tag definition keeps native Detach from queuing
        // stack tags. Its empty definition creates no implicit runtime chain.
        TagTypeClass tagType("E12TRLINKTAG");
        TriggerTypeClass type("E12TRLINKTYPE");
        Tag tag(tagType), unrelatedTag(tagType);
        Runtime observer(type), unrelated(type);
        const auto reset=[&] {
            tag.calls=unrelatedTag.calls=observer.calls=unrelated.calls=0;
        };
        const auto quiet=[&] { return unrelatedTag.calls==0 && unrelated.calls==0; };
        {
            auto* tail=new Runtime(type);
            auto* remaining=new Runtime(type);
            auto* middle=new Runtime(type);
            auto* head=new Runtime(type);
            tag.Link(tail); tag.Link(remaining); tag.Link(middle); tag.Link(head);
            reset();
            delete middle;
            Check(tag.Trigger==head && head->LinkedTo==remaining && remaining->LinkedTo==tail &&
                !tail->LinkedTo && head->calls==1 && remaining->calls==0 && tail->calls==0 &&
                tag.calls==0 && observer.calls==0 && quiet(),
                "E12 deleting a middle trigger repairs only its direct predecessor");
            reset(); tail->calls=0;
            delete head;
            Check(tag.Trigger==remaining && remaining->LinkedTo==tail && tag.calls==1 &&
                remaining->calls==0 && tail->calls==0 &&
                observer.calls==0 && quiet(),
                "E12 deleting the chain head advances only its owning tag");
            reset();
            delete tail;
            Check(tag.Trigger==remaining && !remaining->LinkedTo && remaining->calls==1 &&
                tag.calls==0 && observer.calls==0 && quiet(),
                "E12 deleting the chain tail clears only its direct predecessor link");
            reset();
            delete remaining;
            Check(!tag.Trigger && tag.calls==1 && observer.calls==0 && quiet() &&
                !tag.Is_Marked_To_Delete() && ObjectsToDelete.Count()==pending,
                "E12 deleting the final trigger empties a live typed tag without deferred deletion");
        }
        {
            auto* old=new Runtime(type);
            auto* current=new Runtime(type);
            tag.Trigger=old; observer.LinkedTo=old;
            tag.Trigger=current; observer.LinkedTo=current;
            reset();
            delete old;
            Check(tag.Trigger==current && observer.LinkedTo==current && tag.calls==0 &&
                observer.calls==0 && current->calls==0 && quiet(),
                "E12 reassigning tag heads and trigger links retires both old subscriptions");
            reset();
            delete current;
            Check(!tag.Trigger && !observer.LinkedTo && tag.calls==1 && observer.calls==1 && quiet(),
                "E12 a newly rebound trigger invalidates its tag and predecessor once each");
            auto* cleared=new Runtime(type);
            tag.Trigger=cleared; observer.LinkedTo=cleared;
            tag.Trigger=nullptr; observer.LinkedTo=nullptr;
            reset();
            delete cleared;
            Check(tag.calls==0 && observer.calls==0 && quiet(),
                "E12 explicitly clearing both trigger links removes their notification edges");
        }
        {
            alignas(Runtime) unsigned char storage[sizeof(Runtime)];
            auto* reused=new (static_cast<void*>(storage)) Runtime(type);
            tag.Trigger=reused; observer.LinkedTo=reused;
            reset();
            reused->~Runtime();
            Check(!tag.Trigger && !observer.LinkedTo && tag.calls==1 && observer.calls==1 && quiet(),
                "E12 explicit trigger destruction removes all incoming links before address reuse");
            reused=new (static_cast<void*>(storage)) Runtime(type);
            reset();
            Detach_This_From_All(reused,false);
            Check(tag.calls==0 && observer.calls==0 && quiet(),
                "E12 a new trigger at the retired address inherits no old subscribers");
            observer.LinkedTo=reused;
            reused->~Runtime();
            Check(!observer.LinkedTo && observer.calls==1 && tag.calls==0 && quiet(),
                "E12 a reused trigger address notifies only its fresh predecessor");
        }
        {
            auto* definition=new TriggerTypeClass("E12TRLINKGONE");
            Runtime affected(*definition);
            // Type definitions deliberately retain the native abstract-type
            // notification path, including unrelated registered receivers.
            tag.typeCalls=unrelatedTag.typeCalls=observer.typeCalls=unrelated.typeCalls=0;
            delete definition;
            Check(!affected.Class && affected.typeCalls==1 && observer.Class==&type &&
                unrelated.Class==&type && observer.typeCalls==1 && unrelated.typeCalls==1 &&
                tag.Class==&tagType && unrelatedTag.Class==&tagType && tag.typeCalls==1 &&
                unrelatedTag.typeCalls==1 && !affected.Is_Marked_To_Delete() &&
                !tag.Is_Marked_To_Delete() && !unrelatedTag.Is_Marked_To_Delete(),
                "E12 trigger type deletion retains native broad notification and clears only matching classes");
        }
        Check(!tag.Trigger && !unrelatedTag.Trigger && !observer.LinkedTo && !unrelated.LinkedTo &&
            ObjectsToDelete.Count()==pending,
            "E12 trigger fixtures leave no stack runtime in a tag chain or deferred deletion queue");
    }
    {
        TagTypeClass owner("E12TRHOST");
        owner.FirstTrigger=new TriggerTypeClass("E12TRFIRST");
        owner.FirstTrigger->LinkedTo=new TriggerTypeClass("E12TRLAST");
        TagClass tag(&owner);
        auto* head=tag.Trigger;
        auto* tail=head ? head->LinkedTo : nullptr;
        delete tail;
        Check(head && tail && tag.Trigger==head && !head->LinkedTo,
            "E12 a tag constructed from two trigger definitions tracks the original tail");
        delete head;
        Check(!tag.Trigger, "E12 a tag constructed from definitions tracks the original head");
    }
    Check(Tags.Count()==tags && Triggers.Count()==triggers && TagTypes.Count()==tagTypes &&
        TriggerTypes.Count()==triggerTypes && ObjectsToDelete.Count()==pending,
        "E12 trigger link fixtures restore runtime and definition registries");
}
