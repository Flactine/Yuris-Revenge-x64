// SPDX-License-Identifier: GPL-3.0-or-later
// Bake only the configured clip and only mesh ancestry, once during import.
// DirectXMath uses row vectors. Game poses are column matrices in Z,X,Y order.
struct Track {
    Stream time, value;
    bool quaternion, step;
    float At(size_t k) const { return read<float>(time.base+k*time.stride); }
    XMVECTOR Key(size_t k) const {
        const auto* p=value.base+k*value.stride;
        return XMVectorSet(read<float>(p),read<float>(p+4),read<float>(p+8),
                           quaternion ? read<float>(p+12) : 0);
    }
    XMVECTOR Sample(float t) const {
        size_t lo=0, hi=time.count;
        while (lo<hi) {
            size_t mid=lo+(hi-lo)/2;
            if (At(mid)<=t) lo=mid+1;
            else hi=mid;
        }
        auto a=Key(lo ? lo-1 : 0);
        if (quaternion) a=XMQuaternionNormalize(a);
        if (!lo || lo==time.count || step) return a;
        const float f=(t-At(lo-1))/(At(lo)-At(lo-1));
        const auto b=Key(lo);
        return quaternion ? XMQuaternionSlerp(a,XMQuaternionNormalize(b),f) : XMVectorLerp(a,b,f);
    }
};

struct ClipBudget {
    size_t keys{}, samples{};
};
struct Clip {
    const Model& m;
    const Config& cfg;
    std::vector<std::array<int,3>> channels;
    std::vector<Track> tracks;
    ClipBudget& budget;
    size_t ticks{};
    bool used{};
    Clip(const Model& model,const Config& c,const std::string& name,ClipBudget& limits)
        : m(model),cfg(c),budget(limits) {
        if (name.empty()) return;
        const auto& animation=m.animations.at(select(m.animations,name));
        require(cfg.ticks>0 && cfg.ticks<=120 && !animation.channels.empty() &&
            animation.channels.size()<=1024,"invalid animation channels");
        channels.resize(m.nodes.size(),{-1,-1,-1});
        float end=0;
        for (const auto& ch:animation.channels) {
            const auto& s=animation.samplers.at(ch.sampler);
            const auto& node=m.nodes.at(ch.target_node);
            const int dim=ch.target_path=="translation" ? 0 : ch.target_path=="rotation" ? 1 :
                ch.target_path=="scale" ? 2 : -1;
            require(dim>=0 && node.matrix.empty() && (s.interpolation=="STEP" || s.interpolation=="LINEAR"),
                "expected TRS animation with STEP or LINEAR interpolation");
            auto& slot=channels.at(ch.target_node)[dim];
            require(slot<0,"duplicate channel");
            slot=int(tracks.size());
            Track track{Stream(m,s.input,false,false,false,true),Stream(m,s.output,false,false,dim==1),
                        dim==1,s.interpolation=="STEP"};
            budget.keys+=track.time.count;
            require(budget.keys<=262144 && track.time.count==track.value.count,"invalid animation key count");
            float last=-1;
            for (size_t i=0;i<track.time.count;++i) {
                float t=track.At(i);
                auto v=track.Key(i);
                require(t>=0 && t>last && t<=4096.f/cfg.ticks && !XMVector4IsNaN(v) &&
                    !XMVector4IsInfinite(v),"invalid animation sample");
                if (dim==1) require(std::abs(XMVectorGetX(XMVector4LengthSq(v))-1)<.01f,"bad quaternion");
                last=t;
            }
            end=std::max(end,last);
            tracks.push_back(track);
        }
        ticks=std::max(size_t(1),size_t(std::ceil(std::max(0.f,end*cfg.ticks-1.e-5f))));
        require(ticks<=4096,"animation exceeds 4096 ticks");
    }

    XMMATRIX Sample(int id,float t) const {
        const auto& n=m.nodes[id];
        const auto& a=channels[id];
        if (a[0]<0 && a[1]<0 && a[2]<0) return local(n);
        auto xyz=[&](int dim,const auto& v,float def) {
            if (a[dim]>=0) return tracks[a[dim]].Sample(t);
            return v.empty() ? XMVectorReplicate(def) : XMVectorSet(float(v.at(0)),float(v.at(1)),float(v.at(2)),0);
        };
        auto q=XMQuaternionIdentity();
        if (a[1]>=0) q=tracks[a[1]].Sample(t);
        else if (!n.rotation.empty()) {
            const auto& r=n.rotation;
            q=XMQuaternionNormalize(XMVectorSet(float(r.at(0)),float(r.at(1)),float(r.at(2)),float(r.at(3))));
        }
        return XMMatrixScalingFromVector(xyz(2,n.scale,1))*XMMatrixRotationQuaternion(q)*
            XMMatrixTranslationFromVector(xyz(0,n.translation,0));
    }

    void Bake(std::vector<Matrix>& out,int id,const std::vector<int>& parent) {
        if (!ticks) return;
        const auto post=XMMatrixTranslation(-cfg.origin[0],-cfg.origin[1],-cfg.origin[2])*
            XMMatrixScaling(cfg.scale,cfg.scale,cfg.scale);
        auto bind=XMMatrixIdentity();
        bool moves=false;
        size_t depth=0;
        for (int i=id;i>=0;i=parent.at(i)) {
            require(++depth<=64,"animation hierarchy too deep");
            const auto& a=channels[i];
            moves|=a[0]>=0 || a[1]>=0 || a[2]>=0;
            bind*=local(m.nodes[i]);
        }
        if (!moves) return;
        used=true;
        budget.samples+=ticks*depth;
        require(budget.samples<=262144,"animation bake budget exceeded");
        const auto inv=XMMatrixInverse(nullptr,bind*post);
        out.resize(ticks);
        for (size_t k=0;k<ticks;++k) {
            auto world=XMMatrixIdentity();
            for (int i=id;i>=0;i=parent[i]) world*=Sample(i,float(k)/cfg.ticks);
            XMFLOAT4X4 d;
            XMStoreFloat4x4(&d,inv*world*post);
            constexpr int axis[]{2,0,1,3};
            for (int row=0;row<3;++row) for (int col=0;col<4;++col) {
                const float v=d.m[axis[col]][axis[row]];
                require(std::abs(v)<=(col==3 ? 256.f : 16.f),"excessive animation transform");
                out[k][row*4+col]=v;
            }
        }
    }
};
