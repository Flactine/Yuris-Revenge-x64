// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace P17=GameExtensions::OverlayPack;
    constexpr int bytes=2*P17::block+2;
    auto values=std::make_unique<uint16_t[]>(bytes/2);
    auto restored=std::make_unique<uint16_t[]>(bytes/2);
    auto buf=std::make_unique<uint8_t[]>(P17::Limit(bytes)+1);
    values[0]=255;
    values[1]=256;
    values[2]=65534;
    values[3]=P17::empty;
    values[bytes/2-1]=1001;
    const int n=P17::Pack(reinterpret_cast<const uint8_t*>(values.get()),bytes,buf.get(),P17::Limit(bytes));
    CHECK(n>8 && n<=P17::Limit(bytes));
    CCINIClass sample;
    CHECK(sample.Put_UUBlock("OverlayPack",buf.get(),n));
    CHECK(P17::Read(sample,"OverlayPack",restored.get(),bytes,buf.get()));
    CHECK(restored[0]==255 && restored[1]==256 && restored[2]==65534 &&
        restored[3]==P17::empty && restored[bytes/2-1]==1001);
    CHECK(P17::Valid(65534,65535) && !P17::Valid(65534,65534) &&
        P17::Valid(P17::empty,0) && !P17::Valid(-2,65535));
    auto* outBytes=reinterpret_cast<uint8_t*>(restored.get());
    CHECK(!P17::Unpack(buf.get(),n-1,outBytes,bytes));
    CHECK(!P17::Unpack(buf.get(),n+1,outBytes,bytes));
    buf[2]=buf[3]=0;
    CHECK(!P17::Unpack(buf.get(),n,outBytes,bytes));
    CCINIClass mode17, map17;
    char number17[20];
    std::snprintf(number17,sizeof(number17),"%d",int(other.HeapID));
    const auto initial=ore.CreditValue, prior=other.CreditValue;
    const int total17=Tiberiums.Count();
    CHECK(mode17.Put_Int(ore.Name(),"Value",37) && TiberiumClass::Process(mode17));
    CHECK(ore.CreditValue==37);
    CHECK(map17.Put_String("Tiberiums",number17,other.Name()));
    CHECK(map17.Put_Int(other.Name(),"Value",39) && map17.Put_Int(ore.Name(),"Value",41));
    CHECK(TiberiumClass::Process(map17) && Tiberiums.Count()==total17);
    CHECK(ore.CreditValue==41 && other.CreditValue==39);
    ore.CreditValue=initial;
    other.CreditValue=prior;
}
