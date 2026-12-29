// SPDX-License-Identifier: GPL-3.0-or-later
// Tangent frames in model space. The XYZ -> ZXY basis permutation preserves handedness.
unsigned packDirection(Triple t,float sign)
{
    const float len=std::sqrt(t[0]*t[0]+t[1]*t[1]+t[2]*t[2]);
    if (!(len>1.e-12f) || !std::isfinite(len)) return 0;
    auto encode=[&](float x) { return unsigned(511+std::lround(511.f*(x/len))); };
    return encode(t[0]) | (encode(t[1])<<10) | (encode(t[2])<<20) |
        (sign<0 ? 0xc0000000u : 0x40000000u);
}

unsigned orthogonal(const Triple& n,Triple t,float sign)
{
    const float d=n[0]*t[0]+n[1]*t[1]+n[2]*t[2];
    return packDirection({t[0]-n[0]*d,t[1]-n[1]*d,t[2]-n[2]*d},sign);
}

void readTangents(Batch& batch,const Stream& stream,FXMMATRIX world)
{
    require(stream.count==batch.vertices.size(),"tangent count mismatch");
    const float mirror=XMVectorGetX(XMMatrixDeterminant(world))<0 ? -1.f : 1.f;
    batch.tangents.resize(stream.count);
    for (size_t i=0;i<stream.count;++i) {
        auto t=read<XMFLOAT4>(stream.base+stream.stride*i);
        require(std::abs(t.w)==1 && std::isfinite(t.x) && std::isfinite(t.y) &&
                std::isfinite(t.z),"invalid tangent");
        XMFLOAT3 v;
        XMStoreFloat3(&v,XMVector3TransformNormal(XMLoadFloat4(&t),world));
        batch.tangents[i]=orthogonal(batch.vertices[i].n,{v.z,v.x,v.y},t.w*mirror);
    }
}

void generateTangents(Batch& batch)
{
    // Accumulate one frame per indexed vertex, keeping split UV seams separate.
    // A missing or collapsed frame decodes as zero and retains the mesh normal.
    struct Basis { Triple u{},v{}; };
    std::vector<Basis> sums(batch.vertices.size());
    for (size_t j=0;j<batch.indices.size();j+=3) {
        const auto* ids=batch.indices.data()+j;
        const auto &a=batch.vertices[ids[0]], &b=batch.vertices[ids[1]], &c=batch.vertices[ids[2]];
        const float s=b.uv[0]-a.uv[0], t=b.uv[1]-a.uv[1], r=c.uv[0]-a.uv[0], q=c.uv[1]-a.uv[1];
        const float det=s*q-r*t;
        if (std::abs(det)<1.e-12f) continue;
        const float inv=1.f/det;
        for (int k=0;k<3;++k) {
            const float x=b.p[k]-a.p[k], y=c.p[k]-a.p[k];
            const float u=(q*x-t*y)*inv, v=(s*y-r*x)*inv;
            for (int i=0;i<3;++i) {
                auto& f=sums[ids[i]];
                f.u[k]+=u;
                f.v[k]+=v;
            }
        }
    }
    batch.tangents.resize(sums.size());
    for (size_t i=0;i<sums.size();++i) {
        const auto &n=batch.vertices[i].n, &u=sums[i].u, &v=sums[i].v;
        const float sign=(n[1]*u[2]-n[2]*u[1])*v[0]+(n[2]*u[0]-n[0]*u[2])*v[1]+
                         (n[0]*u[1]-n[1]*u[0])*v[2];
        batch.tangents[i]=sign==0 ? 0 : orthogonal(n,u,sign);
    }
}
