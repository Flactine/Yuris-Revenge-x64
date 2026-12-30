// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckPulseTurn()
{
    const int frame=Frame, length=Map.Array.Length(), base=EMPulseClass::EMPulses.Count();
    const bool active=GameActive;
    GameActive=false;
    Frame=800;
    CellClass center,nearby;
    center.CellID=Cell(1,1);
    nearby.CellID=Cell(2,1);
    const int at=MAP_CELL_H+1;
    if (length<=at+1) Map.Array.Resize(at+2);
    auto* oldCenter=length>at ? Map.Array[at] : nullptr;
    auto* oldNearby=length>at+1 ? Map.Array[at+1] : nullptr;
    Map.Array[at]=&center;
    Map.Array[at+1]=&nearby;
    StreamFixture image;
    auto crc=[](const EMPulseClass& pulse) {
        CRCEngine value;
        pulse.Compute_CRC(value);
        return value();
    };
    auto* live=new EMPulseClass(center.CellID,0,12,nullptr);
    const auto expected=crc(*live);
    Check(SUCCEEDED(live->Save(&image,FALSE)) && live->Load(&image)==STG_E_INVALIDFUNCTION,
        "E11 an armed EMP pulse cannot lose its expiry through an in-place load");
    delete live;
    for (bool commit: {false,true}) {
        SwizzleLoadScope scope;
        auto* restored=new EMPulseClass();
        center.IsAffectedByEMP=nearby.IsAffectedByEMP=true;
        GameActive=true;
        Frame=812;
        Check(SUCCEEDED(image.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(restored->Load(&image)),
            "E11 stage a native EMP expiry without replaying its strike");
        EMPulseClass::Update_All();
        Check(EMPulseClass::EMPulses.Count()==base+1 && center.IsAffectedByEMP,
            "E11 an overdue EMP cannot publish before reference commit");
        if (!commit) {
            Swizzler.Discard();
            delete restored;
            EMPulseClass::Update_All();
            Check(EMPulseClass::EMPulses.Count()==base && center.IsAffectedByEMP,
                "E11 failed EMP restore owns neither cell state nor a deferred clock");
        } else {
            Frame=811;
            Check(SUCCEEDED(Swizzler.Reset()) && crc(*restored)==expected,
                "E11 restored EMP keeps the original cell, frame, duration and identity");
            EMPulseClass::Update_All();
            Check(EMPulseClass::EMPulses.Count()==base+1 && center.IsAffectedByEMP,
                "E11 a committed EMP does not expire one turn early");
            ++Frame;
            EMPulseClass::Update_All();
            Check(EMPulseClass::EMPulses.Count()==base && !center.IsAffectedByEMP && nearby.IsAffectedByEMP,
                "E11 expiry clears only cells in the restored pulse footprint");
        }
        GameActive=false;
    }
    struct Probe final : EMPulseClass {
        int& log;
        int digit;
        Probe(Cell cell,int duration,int& result,int id) :
            EMPulseClass(cell,0,duration,nullptr),log(result),digit(id) {}
        ~Probe() override { log=10*log+digit; }
    };
    int order=0;
    new Probe(center.CellID,2,order,1);
    auto* cancelled=new Probe(center.CellID,1,order,2);
    new Probe(center.CellID,3,order,3);
    delete cancelled;
    Frame+=3;
    EMPulseClass::Update_All();
    Check(order==231 && EMPulseClass::EMPulses.Count()==base,
        "E11 a frame jump delivers simultaneous and overdue EMP expiries in reverse roster order");
    Frame=INT_MAX-1;
    auto* late=new EMPulseClass(center.CellID,0,20,nullptr);
    ++Frame;
    EMPulseClass::Update_All();
    const bool stillPresent=EMPulseClass::EMPulses.Count()==base+1;
    Check(stillPresent,"E11 future EMP expiry cannot wrap into the current frame");
    if (stillPresent) delete late;
    Map.Array[at]=oldCenter;
    Map.Array[at+1]=oldNearby;
    Map.Array.Resize(length);
    GameActive=active;
    Frame=frame;
}
