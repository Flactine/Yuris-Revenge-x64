// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "variants.h"
#include <list>
#include <unordered_map>
class ObjectTypeClass;
struct VoxelDataStruct;
struct ID3D11Device;
struct ID3D11DeviceContext;
namespace YR::Glb {
struct DeviceView {
    ID3D11Device* device{};
    ID3D11DeviceContext* context{};
};
struct Sample {
    float depth = -1.e10f;
    unsigned char color = 0, surface = 0, nx = 0, ny = 0;
    unsigned rgb{}, emission{};
};
struct Lighting {
    std::array<float,4> light, halfVector;
};
Lighting Sun(float dx, float dy);
struct Layer {
    // Owned by the same type as the pose cache. Used only by the CPU fallback.
    const Part* caster{};
    Matrix pose{};
    size_t generation{};
    int x{}, y{}, w{}, h{};
    bool gpu{}, emissive{};
    std::vector<Sample> samples;
    std::shared_ptr<const Ramps> ramps;
    size_t Cost() const { return samples.size()*sizeof(Sample); }
};
Layer ProjectBounds(const Part&, const Matrix&);
size_t PoseHash(const Matrix&);
bool RasterDX(DeviceView, const Part&, const Matrix&, Layer&);
void DropDevice(ID3D11Device*) noexcept;
struct Bitmap {
    int x{}, y{}, w{}, h{};
    Bytes pixels;
    // IIRRGGBB, optionally followed per pixel by emission (Q4.4 strength + RGB).
    std::vector<unsigned> rgb;
    bool emissive{};
};
struct Ground {
    std::array<Matrix,3> projection{};
    int lower[2]{160,160}, upper[2]{-160,-160};
    void Add(int,const Part&,const Matrix&,float dx,float dy);
    void Bounds(Bitmap&) const;
};
struct Pose {
    const Part* part;
    Matrix view;
    Layer layer;
};
struct Cache {
    std::list<Pose> recent;
    std::unordered_multimap<size_t, std::list<Pose>::iterator> index;
    size_t bytes{}, serial{};
    const Layer& Project(const Part&, const Matrix&, DeviceView = {});
};
struct Picture {
    std::array<size_t,3> generation{};
    int minutes = -2;
    float dx{}, dy{};
    Bitmap image, shadow;
};
enum class Role { Vehicle, Aircraft, Projectile, Turret, Barrel, Debris };
inline int DebrisSlot(Role role,int slot) {
    if (role==Role::Turret) return slot-1;
    if (role==Role::Barrel) return slot==2 ? 0 : -1;
    return slot;
}
struct ModelArt {
    Role role=Role::Vehicle;
    ~ModelArt();
    Result model;
    std::string section;
    Variants variants;
    Triple headlights{}; // Forward offset, half spacing and reach in mesh pixels.
    std::array<Cache,3> caches;
    // Each slot belongs to a single model, so part generations suffice.
    std::array<Picture,32> pictures;
    Picture& Resolve(const std::array<const Layer*,3>&, int minutes, float dx, float dy);
    bool logged = false;
    bool hasMove{}, loggedMove{}, loggedFire{};
};
struct ResolveStats {
    size_t draws{}, maps{}, bytes{}, shadowDraws{};
};
Picture* ComposeDX(DeviceView, const ModelArt&, const std::array<Matrix,3>&, int minutes,
                   float dx, float dy, ResolveStats* stats=nullptr, PartIds selected=DefaultParts);
void Composite(const std::array<const Layer*,3>& layers, Bitmap& picture,
               Bitmap* shadow = nullptr, float dx = 0, float dy = 0);
// Map native rigid roles to contiguous mesh and motion slots. A building's
// visible base is SHP, so slot zero is its rotating turret or lone gun.
template<class Get>
std::array<const char*,3> RigidNodes(Config& cfg, Role role, Get get)
{
    constexpr auto body="Model3D.Body.HVA", turret="Model3D.Turret.HVA", gun="Model3D.Barrel.HVA";
    if (role==Role::Turret) {
        cfg.nodes={get("Model3D.Turret","tur"),get("Model3D.Barrel",""),""};
        return {turret,cfg.nodes[1].empty() ? nullptr : gun,nullptr};
    }
    if (role==Role::Barrel) {
        cfg.nodes={get("Model3D.Barrel","barrel"),"",""};
        return {gun,nullptr,nullptr};
    }
    cfg.nodes={get("Model3D.Body","body"),"",""};
    return {body,nullptr,nullptr};
}
bool Fetch(const char*, ObjectTypeClass&, Role);
ModelArt* Find(const ObjectTypeClass*);
void Release(const ObjectTypeClass*);
void Retire(const ObjectTypeClass*);
void Share(const ObjectTypeClass*,const ObjectTypeClass*,int slot);
ModelArt* Debris(const ObjectTypeClass*,int& slot,const VoxelDataStruct*& native);
}
