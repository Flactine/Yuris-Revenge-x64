// SPDX-License-Identifier: GPL-3.0-or-later
// Included in AIField. Keep only live orders, including independent production
// lines. No per-offer walk over World/Facts, no UI card or selection dependency.
namespace {
std::map<int,std::map<int,FactoryClass*>> commitments;
std::map<int,int> factoryOwners;
void TrackOrder(FactoryClass& f,bool assigned) {
    const int id=f.Fetch_ID();
    if (const auto it=factoryOwners.find(id);it!=factoryOwners.end()) {
        const auto bucket=commitments.find(it->second);
        if (bucket!=commitments.end()) {
            bucket->second.erase(id);
            if (bucket->second.empty()) commitments.erase(bucket);
        }
        factoryOwners.erase(it);
    }
    if (assigned && f.Get_House() && f.Get_Object()) {
        const int owner=f.Get_House()->Fetch_ID();
        commitments[owner][id]=&f;
        factoryOwners[id]=owner;
    }
}
}
