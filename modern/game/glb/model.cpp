// SPDX-License-Identifier: GPL-3.0-or-later
#include "model.h"

#define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_NO_FS
#define TINYGLTF_NO_EXTERNAL_IMAGE
#define TINYGLTF_NO_STB_IMAGE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include "tiny_gltf.h"
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <optional>

namespace YR::Glb {
namespace {
using namespace DirectX;
using Model = tinygltf::Model;
void require(bool ok, const char* why)
{
    if (!ok) throw std::runtime_error(why);
}

// The game has already resolved the loose/MIX file. Never follow model URIs.
// Embedded image bytes stay in the BIN chunk for our bounded WIC decoder.
Model ParseBinary(Bytes bytes)
{
    tinygltf::TinyGLTF parser;
    parser.SetLoadExternalImages(false);
    parser.SetImageLoader([](tinygltf::Image* image, int, std::string*, std::string*,
                             int, int, const unsigned char*, int, void*) {
        return image && image->bufferView >= 0;
    }, nullptr);
    Model model;
    std::string error, warning;
    if (!parser.LoadBinaryFromMemory(&model, &error, &warning, bytes.data(), unsigned(bytes.size()), ""))
        throw std::runtime_error(error.empty() ? "invalid GLB" : error);
    return model;
}

template<class T> T read(const unsigned char* p)
{
    T v;
    std::memcpy(&v, p, sizeof v);
    return v;
}

// Never dereference an unaligned or out-of-view glTF accessor.
struct Stream {
    const unsigned char* base;
    size_t count, stride, width;

    Stream(const Model& m, int id, bool index = false, bool uv = false, bool tangent = false, bool times = false)
    {
        const auto& a = m.accessors.at(id);
        const auto& v = m.bufferViews.at(a.bufferView);
        const auto& buf = m.buffers.at(v.buffer).data;
        require(!a.sparse.isSparse && (!a.normalized || uv) && a.count && a.count <= 6000000, "unsupported accessor");
        if (times) {
            require(a.type==TINYGLTF_TYPE_SCALAR && a.componentType==TINYGLTF_COMPONENT_TYPE_FLOAT,
                    "expected float animation time");
            width=4;
        } else if (uv) {
            require(a.type==TINYGLTF_TYPE_VEC2,"expected UV pair");
            if (!a.normalized && a.componentType==TINYGLTF_COMPONENT_TYPE_FLOAT) width=8;
            else if (a.normalized && a.componentType==TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) width=4;
            else if (a.normalized && a.componentType==TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) width=2;
            else throw std::runtime_error("bad UV format");
        } else if (tangent) {
            require(a.type==TINYGLTF_TYPE_VEC4 && a.componentType==TINYGLTF_COMPONENT_TYPE_FLOAT,
                    "expected float4 tangent");
            width=16;
        } else if (index) {
            require(a.type == TINYGLTF_TYPE_SCALAR, "expected scalar index");
            switch (a.componentType) {
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE: width = 1; break;
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: width = 2; break;
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT: width = 4; break;
            default: throw std::runtime_error("bad index format");
            }
        } else {
            require(a.type == TINYGLTF_TYPE_VEC3 && a.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT,
                    "expected float3 vertex");
            width = 12;
        }
        count = a.count;
        stride = v.byteStride ? v.byteStride : width;
        require(stride >= width && stride <= 252 && v.byteOffset <= buf.size() &&
                v.byteLength <= buf.size() - v.byteOffset && a.byteOffset <= v.byteLength &&
                width + (count - 1) * stride <= v.byteLength - a.byteOffset, "accessor out of bounds");
        base = buf.data() + v.byteOffset + a.byteOffset;
    }

    UV coords(size_t i) const
    {
        const auto p=base+stride*i;
        if (width==8) return read<UV>(p);
        if (width==4) return {read<unsigned short>(p)/65535.f,read<unsigned short>(p+2)/65535.f};
        return {p[0]/255.f,p[1]/255.f};
    }
    unsigned index(size_t i) const
    {
        const auto p = base + stride * i;
        return width == 1 ? *p : width == 2 ? read<unsigned short>(p) : read<unsigned>(p);
    }
};

XMMATRIX local(const tinygltf::Node& node)
{
    if (!node.matrix.empty()) {
        require(node.matrix.size() == 16, "bad node matrix");
        XMFLOAT4X4 m;
        for (int i = 0; i < 16; ++i) m.m[i / 4][i % 4] = float(node.matrix[i]);
        return XMLoadFloat4x4(&m);
    }
    auto vec = [](const auto& a, float fallback) {
        if (a.empty()) return XMVectorReplicate(fallback);
        require(a.size() == 3, "bad node transform");
        return XMVectorSet(float(a[0]), float(a[1]), float(a[2]), 0);
    };
    auto q = XMQuaternionIdentity();
    const auto& r = node.rotation;
    if (!r.empty()) {
        require(r.size() == 4, "bad rotation");
        q = XMQuaternionNormalize(XMVectorSet(float(r[0]), float(r[1]), float(r[2]), float(r[3])));
    }
    return XMMatrixScalingFromVector(vec(node.scale, 1)) * XMMatrixRotationQuaternion(q) *
           XMMatrixTranslationFromVector(vec(node.translation, 0));
}

template<class T>
int select(const std::vector<T>& items, const std::string& key)
{
    int found = -1;
    for (int i = 0; i < int(items.size()); ++i) {
        if (key == items[i].name || key == "#" + std::to_string(i)) {
            require(found < 0, "ambiguous name");
            found = i;
        }
    }
    require(found >= 0, "configured node, material or animation not found");
    return found;
}

#include "animation.inc"
#include "tangent.inc"
#include "material.inc"

Part load(const Model& m, const Config& cfg, int node, Materials& materials,
          const std::vector<int>& parent, size_t& vertices, size_t& indices)
{
    auto& root = m.nodes.at(node);
    require(root.skin < 0 && root.mesh >= 0, "expected a rigid mesh node");
    auto world = XMMatrixIdentity();
    for (int depth = 0; node >= 0; node = parent.at(node)) {
        require(depth++ < 64, "cyclic or excessively deep scene");
        world *= local(m.nodes.at(node));
    }
    world *= XMMatrixTranslation(-cfg.origin[0], -cfg.origin[1], -cfg.origin[2]);
    world *= XMMatrixScaling(cfg.scale, cfg.scale, cfg.scale);
    auto normalMatrix = XMMatrixTranspose(XMMatrixInverse(nullptr, world));
    require(!XMMatrixIsNaN(normalMatrix) && !XMMatrixIsInfinite(normalMatrix), "singular transform");
    Part out;
    for (const auto& prim : m.meshes.at(root.mesh).primitives) {
        require(prim.mode == TINYGLTF_MODE_TRIANGLES && prim.targets.empty(), "expected rigid triangles");
        require(out.batches.size() < 512, "too many material batches");
        auto& batch = out.batches.emplace_back();
        materials.apply(batch,prim.material);
        Stream pos(m, prim.attributes.at("POSITION")), norm(m, prim.attributes.at("NORMAL"));
        vertices += pos.count;
        require(norm.count == pos.count && vertices <= 2000000, "invalid or excessive vertices");
        std::optional<Stream> uv;
        if (batch.diffuse.width || batch.metalRough.width || batch.normal.width || batch.emissive.width) {
            uv.emplace(m,prim.attributes.at("TEXCOORD_0"),false,true);
            require(uv->count==pos.count,"UV count mismatch");
        }
        batch.vertices.resize(pos.count);
        for (size_t i = 0; i < pos.count; ++i) {
            auto p = read<XMFLOAT3>(pos.base + i * pos.stride);
            auto n = read<XMFLOAT3>(norm.base + i * norm.stride);
            XMStoreFloat3(&p, XMVector3TransformCoord(XMLoadFloat3(&p), world));
            XMStoreFloat3(&n, XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&n), normalMatrix)));
            auto& v = batch.vertices[i];
            v = {{p.z, p.x, p.y}, {n.z, n.x, n.y}};
            if (uv) {
                v.uv=uv->coords(i);
                require(std::abs(v.uv[0])<=4096 && std::abs(v.uv[1])<=4096,"invalid UV");
            }
            for (int k = 0; k < 3; ++k) {
                require(std::abs(v.p[k]) <= 255 && std::isfinite(v.n[k]), "invalid vertex or scale");
                out.lo[k] = std::min(out.lo[k], v.p[k]);
                out.hi[k] = std::max(out.hi[k], v.p[k]);
            }
        }
        auto index = [&](const Stream* stream) {
            size_t count = stream ? stream->count : pos.count;
            indices += count;
            require(count % 3 == 0 && indices <= 6000000, "bad or excessive triangle count");
            batch.indices.resize(count);
            for (size_t i = 0; i < count; ++i) {
                unsigned j = stream ? stream->index(i) : unsigned(i);
                require(j < pos.count, "bad vertex index");
                batch.indices[i] = j;
            }
        };
        if (prim.indices < 0) index(nullptr);
        else { Stream ids(m, prim.indices, true); index(&ids); }
        if (batch.normal.width) {
            ++out.normalBatches;
            const auto it=prim.attributes.find("TANGENT");
            if (it!=prim.attributes.end()) {
                Stream tangent(m,it->second,false,false,true);
                readTangents(batch,tangent,world);
            } else {
                ++out.generated;
                generateTangents(batch);
            }
        }
        if (batch.emission) ++out.emitters;
        const unsigned faces = unsigned(batch.indices.size() / 3);
        out.triangles += faces;
        if (batch.tint >= 16 && batch.tint <= 31) out.remapped += faces;
    }
    require(out.triangles > 0, "empty mesh");
    for (int i = 0; i < 3; ++i)
        require(out.hi[i]-out.lo[i] <= 192, "oversized part");
    out.frames.push_back(Identity);
    return out;
}
} // namespace

// Optional external rigid transforms. Geometry never enters an HVA or VXL decoder.
bool ValidMotion(const Bytes& hva)
{
    if (hva.size() < 88 || read<unsigned>(hva.data()+20) != 1) return false;
    unsigned frames = read<unsigned>(hva.data()+16);
    if (!frames || frames > 4096 || 40 + 48 * frames != hva.size()) return false;
    for (size_t i = 40; i < hva.size(); i += 4) {
        const float limit = (i-40) % 16 == 12 ? 3072.f : 16.f;
        if (!(std::abs(read<float>(hva.data()+i)) <= limit)) return false;
    }
    return true;
}

bool DecodeMotion(const Bytes& hva, Part& part)
{
    if (!ValidMotion(hva) || !part.triangles) return false;
    part.clip.clear();
    part.frames.resize(read<unsigned>(hva.data()+16));
    for (size_t i=0; i<part.frames.size(); ++i) {
        auto& frame = part.frames[i];
        std::memcpy(frame.data(), hva.data()+40+48*i, 48);
        for (int j : {3,7,11}) frame[j] /= 12.f;
    }
    return true;
}

Result Import(Bytes data, const Config& cfg)
{
    try {
        require(data.size() >= 28 && data.size() <= MaxFile && read<unsigned>(&data[0]) == 0x46546c67 &&
                read<unsigned>(&data[4]) == 2 && read<unsigned>(&data[8]) == data.size() &&
                read<unsigned>(&data[12]) <= 4 * 1024 * 1024, "bad GLB 2 header or size");
        require(cfg.scale > 0 && std::isfinite(cfg.scale) && !cfg.nodes[0].empty(), "bad config");
        const auto m = ParseBinary(std::move(data));
        require(m.nodes.size() <= 4096 && m.materials.size() <= 256 && m.buffers.size() == 1 &&
                m.buffers[0].uri.empty() && (m.extensionsRequired.empty() ||
                (m.extensionsRequired.size()==1 && m.extensionsRequired[0]=="KHR_materials_emissive_strength")), "unsupported GLB resources");
        std::vector<int> parent(m.nodes.size(), -1);
        for (int i = 0; i < int(m.nodes.size()); ++i) {
            for (int c : m.nodes[i].children) {
                require(parent.at(c) < 0, "multiple parents");
                parent[c] = i;
            }
        }
        ClipBudget budget;
        Clip clip(m,cfg,cfg.animation,budget);
        Clip move(m,cfg,cfg.move,budget);
        Clip fire(m,cfg,cfg.fire,budget);
        Materials materials{m,cfg};
        // Preserve exact single names (including commas) on old art.
        require(cfg.team.empty() || cfg.teams.empty(),"conflicting team material keys");
        if (!cfg.team.empty()) materials.owner[select(m.materials,cfg.team)]=true;
        if (!cfg.teams.empty()) {
            size_t first=0;
            for (;;) {
                const auto next=cfg.teams.find(',',first);
                auto key=cfg.teams.substr(first,next-first);
                key.erase(0,key.find_first_not_of(" \t"));
                require(!key.empty(),"empty team material");
                key.erase(key.find_last_not_of(" \t")+1);
                auto id=select(m.materials,key);
                require(!materials.owner[id],"duplicate team material");
                materials.owner[id]=true;
                if (next==std::string::npos) break;
                first=next+1;
            }
        }
        auto ramps=makeRamps(cfg);
        Result result;
        // A middle gray provides the engine's current per-channel scene gain.
        // It never controls the authored hue of a GLB pixel.
        result.neutral=nearest(cfg,{144,144,144});
        auto gray=cfg.palette.data()+3*result.neutral;
        result.level=(unsigned(gray[0])+gray[1]+gray[2]+1)/3;
        size_t vertices = 0, indices = 0;
        require(cfg.extraNodes.size()<=255,"excessive variants");
        result.extra.resize(cfg.extraNodes.size());
        std::vector<bool> chosen(m.nodes.size());
        auto readPart=[&](Part& part,const std::string& node) {
            int id=select(m.nodes,node);
            require(!chosen[id],"duplicate part");
            chosen[id]=true;
            part=load(m,cfg,id,materials,parent,vertices,indices);
            part.ramps=ramps;
            clip.Bake(part.clip,id,parent);
            move.Bake(part.move,id,parent);
            fire.Bake(part.fire,id,parent);
        };
        for (size_t i=0;i<3;++i)
            if (!cfg.nodes[i].empty()) readPart(result.parts[i],cfg.nodes[i]);
        for (size_t i=0;i<result.extra.size();++i)
            readPart(result.extra[i],cfg.extraNodes[i]);
        require(!clip.ticks || clip.used,"animation does not affect selected parts");
        require(!move.ticks || move.used,"move clip does not affect selected parts");
        require(!fire.ticks || fire.used,"fire clip does not affect selected parts");
        for (size_t i=0;i<m.materials.size();++i)
            require(!materials.owner[i] || materials.used[i],"team material invisible on selected parts");
        return result;
    } catch (const std::exception& e) {
        Result failed;
        failed.error = e.what();
        return failed;
    }
}
} // namespace YR::Glb
