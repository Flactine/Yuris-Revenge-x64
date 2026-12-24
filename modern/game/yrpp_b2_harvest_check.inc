// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace H24=GameExtensions::Battle::Gather;
    YR_BHarvestV1 request{};
    request.struct_size=sizeof(request);
    request.taken=73;
    CHECK(B::Operations()->harvest_cell && B::Operations()->harvest_cell(0,&request)==YR_SIM_DENIED);
    CHECK(request.taken==73);
    CHECK(H24::Amount(0,0)==1 && H24::Amount(3,0)==4 && H24::Amount(3,4)==4);
    CHECK(H24::Amount(3,1)==1 && !H24::Amount(3,-1) && !H24::Amount(-1,1));
    int cash=-1;
    CHECK(H24::Price(3,5,1.,1,.5,0,0,cash) && cash==23);
    CHECK(!H24::Price(1,1,1.,0,0.,0x7fffff7f,.25,cash) && cash==23);
    CHECK(!H24::Price(2,INT_MAX,2.,0,0.,0,0,cash) && cash==23);
    CHECK(!H24::Price(1,2,-1.,0,0.,1,0,cash) && cash==23);
    CHECK(H24::Price(1,2,-1.,0,0.,2,0,cash) && cash==-2);
}
