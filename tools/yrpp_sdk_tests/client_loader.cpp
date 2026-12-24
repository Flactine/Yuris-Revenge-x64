// SPDX-License-Identifier: GPL-3.0-or-later
#include <yrpp_catalog.hpp>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cwchar>

struct Registry {
    struct Slot { const void* ptr{}; uint32_t bytes{}; };
    Slot hud{},factory{};
    Slot* Lookup(const char* id) {
        if (!std::strcmp(id,"Kaleidoscope.HUD")) return &hud;
        if (!std::strcmp(id,"Phobos.HUD")) return &factory;
        return nullptr;
    }
    static int32_t __cdecl Put(void* ctx,const char* id,uint32_t abi,const void* ptr,uint32_t n) {
        auto* slot=static_cast<Registry*>(ctx)->Lookup(id);
        if (!slot || abi!=1 || slot->ptr || !ptr) return 1;
        *slot={ptr,n};
        return 0;
    }
    static const void* __cdecl Find(void* ctx,const char* id,uint32_t abi,uint32_t n) {
        auto* slot=static_cast<Registry*>(ctx)->Lookup(id);
        return slot && abi==1 && n<=slot->bytes ? slot->ptr : nullptr;
    }
};
struct Module {
    HMODULE handle{};
    const YR_ExtensionApiV1* api{};
    YR_ExtensionHostV1 host{sizeof(YR_ExtensionHostV1),1};
    void* state{};
    const YR_ServiceHooksV1* hooks{};
    int (__cdecl *check)(){};
    void Open(const wchar_t* path,YR_ServicesV1& services) {
        handle=LoadLibraryW(path);
        assert(handle);
        const auto entry=reinterpret_cast<YR_ExtensionQuery>(GetProcAddress(handle,YR_EXTENSION_QUERY_EXPORT));
        assert(entry && !entry(99) && !entry(2));
        api=entry(1);
        assert(api && api->struct_size>=sizeof(*api) && api->abi_version==1 && api->start && api->stop);
        assert(api->start(nullptr,&state) && !api->start(&host,&state));
        void* duplicate=nullptr;
        assert(api->start(&host,&duplicate));
        auto query=reinterpret_cast<YR_ExtensionServicesQuery>(GetProcAddress(handle,YR_SERVICES_QUERY_EXPORT));
        check=reinterpret_cast<decltype(check)>(GetProcAddress(handle,"CheckPeer"));
        assert(check && query && !query(2));
        hooks=query(1);
        assert(hooks && hooks->struct_size>=sizeof(*hooks) && hooks->abi_version==1 &&
               hooks->publish && hooks->connect && hooks->disconnect && !hooks->publish(state,&services));
        assert(hooks->publish(state,&services));
        auto broken=services;
        broken.abi_version=99;
        assert(hooks->connect(state,&broken));
        hooks->disconnect(state);
        assert(!check());
    }
    void Close() {
        assert(!check());
        api->stop(state);
        state=nullptr;
        assert(!api->start(&host,&state) && !check());
        api->stop(state);
        assert(FreeLibrary(handle));
        *this={};
    }
};
static void Run(const wchar_t* first,const wchar_t* second=nullptr,bool truncate=false) {
    Registry registry;
    YR_ServicesV1 services{sizeof(services),1,&registry,Registry::Put,Registry::Find};
    Module a,b;
    a.Open(first,services);
    if (second) b.Open(second,services);
    if (truncate) { --registry.hud.bytes; --registry.factory.bytes; }
    services.publish=nullptr;
    assert(!a.hooks->connect(a.state,&services));
    if (second) assert(!b.hooks->connect(b.state,&services));
    services.find=nullptr;
    assert(a.check()==(second && !truncate));
    if (second) assert(b.check()==!truncate);
    if (second) b.hooks->disconnect(b.state);
    a.hooks->disconnect(a.state);
    assert(!a.check() && (!second || !b.check()));
    if (second && !truncate) {
        services.find=Registry::Find;
        const auto saved=registry;
        registry={};
        assert(!a.hooks->connect(a.state,&services) && !a.check());
        a.hooks->disconnect(a.state);
        if (saved.factory.ptr) {
            // Bind a different table, then a prefix from the older provider.
            auto alternate=*static_cast<const YR_ClientFactoryV1*>(saved.factory.ptr);
            alternate.factory=[](const YR_SidebarConfigV2*,const char*,int32_t* n) { *n=2; return 1; };
            registry.factory={&alternate,sizeof(alternate)};
            const bool hudFirst=std::wcscmp(first,L".\\probe_hud.dll")==0;
            assert(!a.hooks->connect(a.state,&services) && a.check()==(hudFirst?2:0));
            assert(!b.hooks->connect(b.state,&services) && b.check()==(hudFirst?0:2));
            b.hooks->disconnect(b.state);
            a.hooks->disconnect(a.state);
            alternate.base.base.base.struct_size=sizeof(alternate.base);
            registry.factory={&alternate.base,sizeof(alternate.base)};
            assert(!a.hooks->connect(a.state,&services) && !a.check());
            assert(!b.hooks->connect(b.state,&services) && !b.check());
            b.hooks->disconnect(b.state);
            a.hooks->disconnect(a.state);
            registry={};
        }
        registry=saved;
        assert(!a.hooks->connect(a.state,&services) && !b.hooks->connect(b.state,&services));
        assert(a.check() && b.check());
        b.hooks->disconnect(b.state);
        a.hooks->disconnect(a.state);
    }
    registry={};
    if (second) b.Close();
    a.Close();
}
int main(int argc,char** argv) {
    constexpr auto hud=L".\\probe_hud.dll",factory=L".\\probe_factory.dll";
    if (argc==2) {
        const bool onlyHud=std::strcmp(argv[1],"hud")==0;
        assert(onlyHud || std::strcmp(argv[1],"factory")==0);
        assert(GetFileAttributesW(onlyHud?factory:hud)==INVALID_FILE_ATTRIBUTES);
        Run(onlyHud?hud:factory);
        return 0;
    }
    Run(hud); Run(factory);
    Run(hud,factory); Run(factory,hud);
    Run(hud,factory,true); Run(factory,hud,true);
    Run(hud,factory);
}
