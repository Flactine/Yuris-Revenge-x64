// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Marker = GameExtensions::Battle::Marker;
    CHECK(Marker::Visible(false,false,false,false) && !Marker::Visible(true,false,false,false) &&
        !Marker::Visible(false,true,false,false) && !Marker::Visible(false,false,true,false) &&
        !Marker::Visible(false,false,false,true));
    auto event=B::Event(YR_B_MARKER);
    event.data.marker={nullptr,YR_B_MARKER_NATIVE|YR_B_MARKER_SELECTED,6,12,-8};
    YR_BRenderV1 canvas{};
    canvas.project=[](YR_BPointV1 in,YR_BPointV1* out)->int32_t {
        if (!GameExtensions::Battle::LocalProvider()) return 0;
        *out=in;
        return 1;
    };
    event.position.x=YR_B_HIDE_PIPS|YR_B_HIDE_BOARD;
    CHECK(Marker::Dispatch(event,canvas,YR_B_MARKER_BEFORE)==6);
    CHECK(!event.data.marker.render && !B::LocalProvider());
    CHECK(!Marker::Dispatch(event,canvas,YR_B_MARKER_AFTER));
    CHECK(!event.data.marker.render && !B::LocalProvider());
    event.position.x=8;
    CHECK(!Marker::Dispatch(event,canvas,YR_B_MARKER_BEFORE));
    event.position.x=-1;
    CHECK(!Marker::Dispatch(event,canvas,YR_B_MARKER_BEFORE));
    event.position.x=YR_B_HIDE_BAR;
    CHECK(Marker::Dispatch(event,canvas,YR_B_MARKER_BEFORE)==YR_B_HIDE_BAR);
}
