// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace W16=GameExtensions::Battle::Widget;
    CHECK(W16::Allowed(true,false,false,true) && !W16::Allowed(false,false,false,true) &&
          !W16::Allowed(true,true,false,true) && !W16::Allowed(true,false,true,true) &&
          !W16::Allowed(true,false,false,false));
    CHECK(W16::TargetMode(5,6)==5 && W16::TargetMode(6,6)==-1 && W16::TargetMode(-2,6)==-1);
    CHECK(W16::Pick(nullptr,774,6,1).registration==42);
    CHECK(!W16::Pick(nullptr,774,6,2).registration && !W16::Pick(nullptr,774,7,1).registration &&
          !W16::Pick(nullptr,774,8,1).registration);
    static int draws;
    draws=0;
    auto event=GameExtensions::Battle::Event(YR_B_UNDERLAY);
    event.data.marker.flags=YR_B_MARKER_SELECTED;
    YR_BRenderV1 canvas{};
    canvas.project=[](YR_BPointV1,YR_BPointV1*)->int32_t {
        if (!GameExtensions::Battle::LocalProvider()) return 0;
        ++draws;
        return 1;
    };
    CHECK(!GameExtensions::Battle::Marker::Dispatch(event,canvas,0));
    CHECK(draws==1 && !event.data.marker.render && !GameExtensions::Battle::LocalProvider());
}
