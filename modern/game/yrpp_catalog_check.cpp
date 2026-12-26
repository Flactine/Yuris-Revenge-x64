// SPDX-License-Identifier: GPL-3.0-or-later
// Intentionally compile with only the standalone SDK include directory.
#include <yrpp_catalog.hpp>
#include <yrpp_counter.hpp>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

namespace {
namespace S=YRpp::Services;
unsigned tables{},members{},checks{};
void Verify(bool test,const char* label) {
    if (!test) {
        std::fprintf(stderr,"failure %u, %s\n",checks,label);
        std::exit(1);
    }
    ++checks;
}
struct Registry {
    const char* id{};
    const void* value{};
    uint32_t bytes{},requested{};
    uint32_t serviceVersion=1;
    static const void* __cdecl Find(void* ctx,const char* name,uint32_t version,uint32_t size) {
        auto& r=*static_cast<Registry*>(ctx);
        r.requested=size;
        return version==r.serviceVersion && r.id && !std::strcmp(r.id,name) && size<=r.bytes ? r.value : nullptr;
    }
    static int32_t __cdecl Put(void* ctx,const char* name,uint32_t version,const void* value,uint32_t size) {
        auto& r=*static_cast<Registry*>(ctx);
        if (version!=r.serviceVersion || r.value) return 1;
        r.id=name; r.value=value; r.bytes=size;
        return 0;
    }
    YR_ServicesV1 Api() { return {sizeof(YR_ServicesV1),1,this,Put,Find}; }
};
template<class T> auto& Prefix(T& table) {
    if constexpr (requires {table.base;}) {
        static_assert(offsetof(T,base)==0);
        return Prefix(table.base);
    } else return table;
}
template<class T> void Prepare(T& table) {
    using C=S::Contract<T>;
    using Root=typename C::Prefix;
    auto& base=Prefix(table);
    static_assert(std::is_same_v<decltype(base),Root&>);
    if constexpr (C::sized) {
        static_assert(offsetof(Root,struct_size)==0);
        base.struct_size=sizeof(T);
    }
    if constexpr (C::versioned) {
        static_assert(offsetof(Root,semantics)==4);
        base.semantics=1;
    }
}
template<class T> void CheckTable(const char* name) {
    using C=S::Contract<T>;
    ++tables;
    T table{};
    Prepare(table);
    Registry r;
    r.serviceVersion=C::version;
    auto api=r.Api();
    Verify(!S::Find<T>(&api) && !S::Find<T>(nullptr),name);
    if constexpr (C::role==S::Role::Extension) {
        Verify(S::Publish(&api,table) && !S::Publish(&api,table) && !std::strcmp(name,r.id) &&
               r.bytes==sizeof(T) && r.value==&table,name);
    } else r={name,&table,sizeof(T),0,C::version};
    if constexpr (C::role==S::Role::Settlement) {
        Verify(!S::Find<T>(&api),name);
        return;
    }
    Verify(S::Find<T>(&api)==&table && r.requested==sizeof(T),name);
    // The registry stays ABI 1 even when the service is ABI 2. A provider
    // publishing only the other version must never satisfy this contract.
    r.serviceVersion=C::version==1 ? 2 : 1;
    Verify(!S::Find<T>(&api),name);
    r.serviceVersion=C::version;
    --r.bytes;
    Verify(!S::Find<T>(&api),name);
    ++r.bytes;
    api.abi_version=2;
    Verify(!S::Find<T>(&api),name);
    api.abi_version=1;
    --api.struct_size;
    Verify(!S::Find<T>(&api),name);
    ++api.struct_size;
    if constexpr (C::versioned) {
        Prefix(table).semantics=2;
        Verify(!S::Find<T>(&api),name);
        Prefix(table).semantics=1;
    }
    if constexpr (C::sized) {
        --Prefix(table).struct_size;
        Verify(!S::Find<T>(&api),name);
        r={}; r.serviceVersion=C::version;
        if constexpr (C::role==S::Role::Extension) Verify(!S::Publish(&api,table),name);
    }
}

template<class F> struct Stub;
template<class R,class... Args> struct Stub<R (__cdecl *)(Args...)> {
    static R __cdecl Call(Args...) { if constexpr (!std::is_void_v<R>) return R{}; }
};
template<auto Field> void CheckSlot(const char* label) {
    using M=S::Member<Field>;
    using T=typename M::Table;
    using C=S::Contract<T>;
    using F=typename M::Function;
    constexpr uint32_t need=M::offset+sizeof(F);
    static_assert(need<=sizeof(T));
    T table{};
    Prepare(table);
    Registry r{C::id,&table,need,0,C::version};
    auto api=r.Api();
    ++members;
    Verify(!S::Callback<Field>(&api),label);
    table.*Field=&Stub<F>::Call;
    if constexpr (C::role==S::Role::Settlement) {
        Verify(!S::Callback<Field>(&api),label);
        r={}; r.serviceVersion=C::version;
        Verify(!S::PublishSettlement(&api,YR_SETTLEMENT_SERVICE,table) &&
               !S::PublishSettlement(&api,YR_SETTLEMENT_PROVIDER_PREFIX,table) &&
               S::PublishSettlement(&api,YR_SETTLEMENT_PROVIDER_PREFIX "example",table),label);
        return;
    }
    Verify(S::Callback<Field>(&api)==table.*Field && r.requested==need,label);
    --r.bytes;
    Verify(!S::Callback<Field>(&api),label);
    ++r.bytes;
    if constexpr (C::sized) {
        Prefix(table).struct_size=need;
        Verify(S::Callback<Field>(&api)==table.*Field,label);
        --Prefix(table).struct_size;
        Verify(!S::Callback<Field>(&api),label);
    }
}
}
int main() {
    static_assert(S::Contract<PhobosAIFieldV1>::version==2 &&
                  S::Contract<PhobosTeamDecisionsV1>::version==2);
#define YRPP_TABLE(Type,Id,Role,Root,Sized,Versioned) CheckTable<Type>(Id);
#define YRPP_MEMBER(Type,Field) CheckSlot<&Type::Field>(#Type "." #Field);
#include <yrpp_contracts.inc>
#undef YRPP_MEMBER
#undef YRPP_TABLE
    std::printf("PASS %u SDK tables, %u slots, %u checks\n",tables,members,checks);
}
