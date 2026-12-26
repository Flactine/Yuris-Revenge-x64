// SPDX-License-Identifier: GPL-3.0-or-later
// Per-firer limits use native scenario IDs. The source may disappear before
// its shot, so never derive the release key from a borrowed Payback pointer.
namespace {
using Shot = BulletClass;
using QuotaKey = std::pair<int,int>;
std::map<QuotaKey,int> activeShots;
struct Contact { int id, ticks; };
using Contacts = std::vector<Contact>;
std::map<const Shot*,Contacts> shotContacts;

void RetireTravel(Shot& b) {
    if (b.Flow.quotaOwner) {
        auto it=activeShots.find({b.Flow.quotaOwner,b.Flow.quotaType});
        if (it!=activeShots.end() && !--it->second) activeShots.erase(it);
        b.Flow.quotaOwner=0;
    }
    if (b.Flow.impacts) shotContacts.erase(&b);
    b.Flow.quotaType=b.Flow.impacts=b.Flow.proximityDamage=0;
}
bool BeginTravel(Shot& b) {
    auto* rules=GameExtensions::Phase3Rules::Travel(b.Class);
    if (!rules) return true;
    if (rules->capacity>=0 && !b.Flow.quotaOwner) {
        if (!b.Firing_Unit()) return false;
        const QuotaKey key{b.Firing_Unit()->Fetch_ID(),b.Class->Fetch_ID()};
        if (!rules->capacity) return false;
        auto& count=activeShots[key];
        if (count>=rules->capacity) return false;
        ++count;
        b.Flow.quotaOwner=key.first;
        b.Flow.quotaType=key.second;
    }
    if (!b.Flow.impacts && rules->radius>0 && rules->impacts) {
        b.Flow.impacts=rules->impacts;
        b.Flow.proximityDamage=rules->damage==INT32_MIN ?
            (b.WeaponType ? b.WeaponType->Attack : b.Strength) : rules->damage;
    }
    return true;
}
bool RestoreTravel(Shot& b,IStream* stream) {
    const int owner=b.Flow.quotaOwner;
    b.Flow.quotaOwner=0;
    if (owner<0 || b.Flow.quotaType<0 || (!owner && b.Flow.quotaType)) return false;
    if (b.Flow.impacts) {
        ULONG count=0,got=0;
        if (stream->Read(&count,sizeof(count),&got)!=S_OK || got!=sizeof(count) || count>1048576) return false;
        if (count) {
            Contacts records(count);
            const ULONG bytes=count*sizeof(Contact);
            if (stream->Read(records.data(),bytes,&got)!=S_OK || got!=bytes) return false;
            int last=0;
            for (auto entry:records) {
                if (entry.id<=last || entry.ticks<0 || entry.ticks>5) return false;
                last=entry.id;
            }
            shotContacts.insert_or_assign(&b,std::move(records));
        }
    }
    if (owner) {
        ++activeShots[{owner,b.Flow.quotaType}];
        b.Flow.quotaOwner=owner;
    }
    return true;
}
}
bool BulletClass::At_Capacity(const TechnoClass& unit,const BulletTypeClass* type) {
    auto* cfg=GameExtensions::Phase3Rules::Travel(type);
    if (!cfg || cfg->capacity<0) return false;
    if (!cfg->capacity) return true;
    const auto it=activeShots.find({unit.Fetch_ID(),type->Fetch_ID()});
    return it!=activeShots.end() && it->second>=cfg->capacity;
}
