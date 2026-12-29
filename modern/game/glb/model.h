// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <string>
#include <memory>
#include <vector>

namespace YR::Glb {
using Bytes = std::vector<unsigned char>;
using Triple = std::array<float, 3>;
using Matrix = std::array<float, 12>;
constexpr Matrix Identity{1,0,0,0, 0,1,0,0, 0,0,1,0};
constexpr int MaxFile = 64 * 1024 * 1024;

struct Config {
    std::array<std::string, 3> nodes{"body", "", ""};
    std::vector<std::string> extraNodes;
    std::string team, teams, animation, move, fire;
    int ticks=15;
    float scale = 1;
    Triple origin{};
    std::array<unsigned char, 768> palette{};
    std::array<unsigned char, 256> overrides{};
};
using UV = std::array<float,2>;
using Ramps = std::array<std::array<unsigned char,32>,256>;
struct Vertex { Triple p, n; UV uv{}; };
struct Texels {
    unsigned width{}, height{}, wrap{};
    Bytes pixels;
    std::vector<unsigned> rgb;
};
struct Image {
    unsigned width{}, height{};
    Bytes rgba;
};
Image DecodeImage(const unsigned char*, unsigned size, bool png, size_t remaining);
struct Batch {
    std::vector<Vertex> vertices;
    std::vector<unsigned> indices;
    unsigned char tint{}, surface=240;
    unsigned rgb{};
    Texels diffuse, metalRough, normal, emissive;
    unsigned emission{}; // Q4.4 bloom strength and display RGB
    // XYZ signed 10-bit components, valid flag and mirror sign. Empty without normal mapping.
    std::vector<unsigned> tangents;
};
// The fire timestamp already belongs to the simulation. No render event
// queue or per-instance state survives a save, pause or change of view.
struct Action {
    unsigned age=~0u;
    bool moving=false;
    static Action At(int frame,int lastShot,bool moving=false) {
        return {lastShot>=0 && frame>=lastShot ? unsigned(frame-lastShot) : ~0u,moving};
    }
};
struct Part {
    std::vector<Batch> batches;
    std::shared_ptr<const Ramps> ramps;
    Triple lo{1e4f,1e4f,1e4f}, hi{-1e4f,-1e4f,-1e4f};
    std::vector<Matrix> frames;
    std::vector<Matrix> clip, move, fire;
    bool Firing(Action action) const { return action.age<fire.size(); }
    const Matrix& Motion(unsigned tick,unsigned clock,Action action={}) const {
        if (Firing(action)) return fire[action.age];
        if (action.moving && !move.empty()) return move[clock%move.size()];
        return clip.empty() ? frames[tick%frames.size()] : clip[clock%clip.size()];
    }
    unsigned triangles{}, remapped{}, normalBatches{}, generated{}, emitters{};
};
using PartIds = std::array<int,3>;
inline constexpr PartIds DefaultParts{0,1,2};
struct Result {
    std::array<Part, 3> parts;
    std::vector<Part> extra;
    const Part& Get(int id) const {
        static const Part absent{};
        if (id<0) return absent;
        return id<3 ? parts[id] : extra.at(id-3);
    }
    std::string error;
    unsigned neutral{}, level{};
};
bool ValidMotion(const Bytes& hva);
bool DecodeMotion(const Bytes& hva, Part& part);
Result Import(Bytes data, const Config& config);
}
