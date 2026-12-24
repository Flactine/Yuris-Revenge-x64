// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Marker = GameExtensions::Battle::Marker;
    CHECK(Marker::ContainsPortrait(4,8,64,56) && !Marker::ContainsPortrait(5,8,64,56) &&
          !Marker::ContainsPortrait(0,-1,64,56) && !Marker::ContainsPortrait(INT32_MAX,0,800,600));
    CHECK(Marker::ValidMetric(PH_VALUE_SUPER,2) && Marker::ValidMetric(PH_VALUE_FACTORY,0) &&
        !Marker::ValidMetric(PH_VALUE_FACTORY,3) && !Marker::ValidMetric(PH_VALUE_STORAGE,5) &&
        !Marker::ValidMetric(0,0) && !Marker::ValidMetric(YR_B_MARKER_SHIELD,-1));
    auto event=B::Event(YR_B_MARKER);
    event.position.z=700;
    event.data.marker.measure=[](int32_t kind,int32_t index,int32_t* value,int32_t* limit)->int32_t {
        if (!B::LocalProvider() || kind!=YR_B_MARKER_SHIELD || index) return 0;
        *value=7; *limit=11; return 1;
    };
    event.data.marker.portrait=[](const YR_TechnoRefV1* ref,int32_t seat,int32_t x,int32_t y)->int32_t {
        return B::LocalProvider() && ref && seat==-1 && x==4 && y==8;
    };
    YR_BRenderV1 canvas{};
    CHECK(Marker::Dispatch(event,canvas,YR_B_MARKER_BEFORE)==YR_B_HIDE_BOARD);
    CHECK(!B::LocalProvider() && !Marker::details && !event.data.marker.measure &&
          !event.data.marker.portrait && !(event.data.marker.flags&YR_B_MARKER_DETAILS));
}
