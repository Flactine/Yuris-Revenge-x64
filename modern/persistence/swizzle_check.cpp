// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "swizzle.h"
#include "reference_kind.h"
#include "saveformat.h"
#include "persiststream.h"
#include "typelist.h"
#include "layer.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include "stream_fixture.h"

EXTERN_C const IID IID_ISwizzle = {0x59D55098, 0xFDD8, 0x4806, {0xA7, 0x0C, 0x6A, 0x82, 0x15, 0x02, 0x5B, 0xDF}};
static_assert(sizeof(void*) == 8);

void Require(bool result, const char* message)
{
	if (!result) { std::fprintf(stderr, "%s\n", message); std::exit(1); }
}

class SavedObject : public IPersistStream {
public:
	ULONG references = 1;
	HRESULT saveResult = S_OK;
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
		if (!out) return E_POINTER;
		*out = nullptr;
		if (id != IID_IUnknown && id != IID_IPersistStream) return E_NOINTERFACE;
		*out = static_cast<IPersistStream*>(this); AddRef(); return S_OK;
	}
	ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
	ULONG STDMETHODCALLTYPE Release() override { return --references; }
	HRESULT STDMETHODCALLTYPE GetClassID(CLSID *id) override { *id = IID_IUnknown; return S_OK; }
	HRESULT STDMETHODCALLTYPE IsDirty() override { return S_FALSE; }
	HRESULT STDMETHODCALLTYPE Load(IStream*) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE Save(IStream *stream, BOOL) override {
		int value = 42;
		return FAILED(saveResult) ? saveResult : Write_Exact(stream, &value, sizeof(value));
	}
	HRESULT STDMETHODCALLTYPE GetSizeMax(ULARGE_INTEGER *size) override { size->QuadPart = 4; return S_OK; }
};

void CheckObjectSaves()
{
	SavedObject object;
	DynamicVectorClass<SavedObject*> list;
	Require(list.Add(&object), "save vector fixture");
	StreamFixture stream;
	Require(Save_Object_Vector(&stream, list) == S_OK && object.references == 1, "save releases queried interface");
	object.saveResult = STG_E_MEDIUMFULL;
	Require(Save_Object_Vector(&stream, list) == STG_E_MEDIUMFULL && object.references == 1, "failed save releases queried interface");
	stream.shortWriteOn = stream.writes + 1;
	Require(FAILED(Save_Object_Vector(&stream, list)) && object.references == 1, "short count write fails before querying object");
	list[0] = nullptr;
	Require(Save_Object_Vector(&stream, list) == E_POINTER, "null object fails explicitly");
	DynamicVectorClass<const int*> references;
	const int target = 17;
	Require(references.Add(&target) && references.Add(nullptr), "const reference vector");
	StreamFixture referenceStream;
	Require(Save_Reference_Vector(&referenceStream, references) == S_OK, "save native-width const references");
	LARGE_INTEGER zero{}; referenceStream.Seek(zero, STREAM_SEEK_SET, nullptr);
	DynamicVectorClass<const int*> loaded;
	SwizzleLoadScope scope;
	Require(Load_Reference_Vector(&referenceStream, loaded) == S_OK && loaded.Count() == 2, "load const references");
	Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&target), const_cast<int*>(&target));
	Require(Swizzler.Reset() == S_OK && loaded[0] == &target && loaded[1] == nullptr, "resolve const and null references");
	referenceStream.shortWriteOn = referenceStream.writes + 2;
	Require(FAILED(Save_Reference_Vector(&referenceStream, references)), "reject partial reference write");
}

void CheckTypeLists()
{
	TypeList<int> source;
	for (int value : {0, -4, 0x7fffffff}) Require(source.Add(value), "type list fixture");
	StreamFixture saved;
	Require(source.Save(&saved) == S_OK, "save type list");
	LARGE_INTEGER zero{};
	saved.Seek(zero, STREAM_SEEK_SET, nullptr);
	TypeList<int> loaded;
	Require(loaded.Load(&saved) == S_OK && loaded.Count() == 3 && loaded[1] == -4, "type list round trip");
	for (ULONG size = 0; size < 16; ++size) {
		StreamFixture truncated;
		Require(source.Save(&truncated) == S_OK, "truncated fixture");
		ULARGE_INTEGER length{}; length.QuadPart = size;
		truncated.SetSize(length); truncated.Seek(zero, STREAM_SEEK_SET, nullptr);
		TypeList<int> list;
		Require(FAILED(list.Load(&truncated)) && list.Count() == 0, "every partial type list fails empty");
	}
	for (int count : {-1, 1048577, 0}) {
		StreamFixture stream; Write_Exact(&stream, &count, sizeof(count));
		stream.Seek(zero, STREAM_SEEK_SET, nullptr);
		TypeList<int> list;
		HRESULT result = list.Load(&stream);
		Require((count == 0 ? result == S_OK : FAILED(result)) && list.Count() == 0, "bounded type list count");
	}
	for (unsigned shortOn : {1U, 2U, 3U, 4U}) {
		StreamFixture stream; stream.shortWriteOn = shortOn;
		Require(FAILED(source.Save(&stream)) && stream.writes == shortOn, "type list stops on short write");
	}
	for (ULONG size = 0; size <= sizeof(unsigned long long); ++size) {
		StreamFixture stream;
		unsigned long long original = 0x123456789abcdef0ULL, value = 0xdeadbeefULL;
		Write_Exact(&stream, &original, size); stream.Seek(zero, STREAM_SEEK_SET, nullptr);
		HRESULT result = Read_Object_Image(&stream, &value, sizeof(value));
		Require(size == sizeof(value) ? result == S_OK && value == original
			: FAILED(result) && value == 0xdeadbeefULL, "partial image leaves destination intact");
	}
}

void CheckLayers()
{
	DynamicVectorClass<ObjectClass*> source;
	auto oldObject = reinterpret_cast<ObjectClass*>(0x123400001010ULL);
	auto newObject = reinterpret_cast<ObjectClass*>(0x567800002020ULL);
	Require(source.Add(oldObject) && source.Add(nullptr), "layer fixture");
	StreamFixture stream;
	Require(Save_Reference_Vector(&stream, source) == S_OK, "save layer references");
	STATSTG stats{}; stream.Stat(&stats, STATFLAG_NONAME);
	Require(stats.cbSize.QuadPart == sizeof(int) + 2 * sizeof(void*), "layer writes full pointer widths");
	LARGE_INTEGER zero{}; stream.Seek(zero, STREAM_SEEK_SET, nullptr);
	DynamicVectorClass<ObjectClass*> loaded;
	SwizzleLoadScope scope;
	Require(Load_Reference_Vector(&stream, loaded) == S_OK, "load layer references");
	Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(oldObject), newObject);
	Require(Swizzler.Reset() == S_OK && loaded.Count() == 2 && loaded[0] == newObject && !loaded[1], "layer high addresses and null restore");
	for (ULONG size = 0; size < stats.cbSize.QuadPart; ++size) {
		StreamFixture truncated; Save_Reference_Vector(&truncated, source);
		ULARGE_INTEGER length{}; length.QuadPart = size;
		truncated.SetSize(length); truncated.Seek(zero, STREAM_SEEK_SET, nullptr);
		DynamicVectorClass<ObjectClass*> rejected;
		Require(FAILED(Load_Reference_Vector(&truncated, rejected)) && rejected.Count() == 0, "partial layer fails empty");
	}
}

int main()
{
	CheckLayers();
	CheckTypeLists();
	CheckObjectSaves();
	auto token = [](ULONG_PTR id) { return reinterpret_cast<void*>(id); };
	SwizzleManagerClass manager;
	static_assert(!SaveFormat::Accepts(2, 0x64000003));
	static_assert(!SaveFormat::Accepts(2, 0x64000004));
	static_assert(!SaveFormat::Accepts(2, 0x64000005));
	static_assert(!SaveFormat::Accepts(2, 0x64000006));
	static_assert(!SaveFormat::Accepts(2, 0x64000007));
	static_assert(!SaveFormat::Accepts(2, 0x64000008));
	static_assert(!SaveFormat::Accepts(2, 0x64000009));
	static_assert(!SaveFormat::Accepts(2, 0x6400000A));
	static_assert(!SaveFormat::Accepts(2, 0x6400000B));
	static_assert(!SaveFormat::Accepts(2, 0x6400000C));
	static_assert(!SaveFormat::Accepts(2, 0x6400000D));
	static_assert(!SaveFormat::Accepts(2, 0x6400000E));
	static_assert(!SaveFormat::Accepts(2, 0x6400000F));
	static_assert(!SaveFormat::Accepts(2, 0x64000010));
	static_assert(!SaveFormat::Accepts(2, 0x64000011));
	static_assert(!SaveFormat::Accepts(2, 0x64000012));
	static_assert(!SaveFormat::Accepts(2, 0x64000013));
	static_assert(!SaveFormat::Accepts(2, 0x64000014));
	static_assert(!SaveFormat::Accepts(2, 0x64000015));
	static_assert(!SaveFormat::Accepts(2, 0x64000016));
	static_assert(!SaveFormat::Accepts(2, 0x64000017));
	static_assert(!SaveFormat::Accepts(2, 0x64000018));
	static_assert(!SaveFormat::Accepts(2, 0x64000019));
	static_assert(!SaveFormat::Accepts(2, 0x6400001A));
	static_assert(!SaveFormat::Accepts(2, 0x6400001B));
	static_assert(!SaveFormat::Accepts(2, 0x6400001C));
	static_assert(!SaveFormat::Accepts(2, 0x6400001D));
	static_assert(!SaveFormat::Accepts(2, 0x6400001E));
	static_assert(!SaveFormat::Accepts(2, 0x6400001F));
	static_assert(!SaveFormat::Accepts(2, 0x64000020));
	static_assert(!SaveFormat::Accepts(2, 0x64000021));
	static_assert(!SaveFormat::Accepts(3, 0x64000020));
	static_assert(!SaveFormat::Accepts(3, 0x64000021));
	static_assert(!SaveFormat::Accepts(3, 0x64000022));
	static_assert(!SaveFormat::Accepts(4, 0x64000021));
	static_assert(!SaveFormat::Accepts(4, 0x64000022));
	static_assert(!SaveFormat::Accepts(4, 0x64000023));
	static_assert(!SaveFormat::Accepts(5, 0x64000022));
	static_assert(!SaveFormat::Accepts(5, 0x64000023));
	static_assert(!SaveFormat::Accepts(5, 0x64000024));
	static_assert(!SaveFormat::Accepts(6, 0x64000025));
	static_assert(!SaveFormat::Accepts(6, 0x64000026));
    static_assert(SaveFormat::Accepts(111, 0x6400009F));
    static_assert(!SaveFormat::Accepts(112, 0x6400009F));
    static_assert(!SaveFormat::Accepts(111, 0x640000A0));
    static_assert(!SaveFormat::Accepts(110, 0x6400009E));
    static_assert(!SaveFormat::Accepts(111, 0x6400009E));
    static_assert(!SaveFormat::Accepts(110, 0x6400009F));
    static_assert(!SaveFormat::Accepts(109, 0x6400009D));
    static_assert(!SaveFormat::Accepts(110, 0x6400009D));
    static_assert(!SaveFormat::Accepts(109, 0x6400009E));
    static_assert(!SaveFormat::Accepts(109, 0x6400009C));
    static_assert(!SaveFormat::Accepts(108, 0x6400009D));
    static_assert(!SaveFormat::Accepts(108, 0x6400009C));
    static_assert(!SaveFormat::Accepts(107, 0x6400009B));
    static_assert(!SaveFormat::Accepts(106, 0x6400009A));
    static_assert(!SaveFormat::Accepts(105, 0x64000093));
    static_assert(!SaveFormat::Accepts(105, 0x6400009A));
    static_assert(!SaveFormat::Accepts(106, 0x64000099));
    static_assert(!SaveFormat::Accepts(106, 0x64000095));
    static_assert(!SaveFormat::Accepts(105, 0x64000099));
    static_assert(!SaveFormat::Accepts(108, 0x6400009B));
    static_assert(!SaveFormat::Accepts(107, 0x6400009C));
    static_assert(!SaveFormat::Accepts(107, 0x6400009A));
    static_assert(!SaveFormat::Accepts(106, 0x6400009B));
    static_assert(!SaveFormat::Accepts(105, 0x64000098));
    static_assert(!SaveFormat::Accepts(104, 0x64000099));
    static_assert(!SaveFormat::Accepts(104, 0x64000097));
    static_assert(!SaveFormat::Accepts(105, 0x64000097));
    static_assert(!SaveFormat::Accepts(104, 0x64000098));
    static_assert(!SaveFormat::Accepts(103, 0x64000096));
    static_assert(!SaveFormat::Accepts(104, 0x64000096));
    static_assert(!SaveFormat::Accepts(103, 0x64000097));
    static_assert(!SaveFormat::Accepts(102, 0x64000095));
    static_assert(!SaveFormat::Accepts(103, 0x64000095));
    static_assert(!SaveFormat::Accepts(102, 0x64000096));
    static_assert(!SaveFormat::Accepts(101, 0x64000094));
    static_assert(!SaveFormat::Accepts(102, 0x64000094));
    static_assert(!SaveFormat::Accepts(101, 0x64000095));
    static_assert(!SaveFormat::Accepts(100, 0x64000093));
    static_assert(!SaveFormat::Accepts(101, 0x64000093));
    static_assert(!SaveFormat::Accepts(100, 0x64000094));
    static_assert(!SaveFormat::Accepts(99, 0x64000092));
    static_assert(!SaveFormat::Accepts(100, 0x64000092));
    static_assert(!SaveFormat::Accepts(99, 0x64000093));
    static_assert(!SaveFormat::Accepts(98, 0x64000091));
    static_assert(!SaveFormat::Accepts(99, 0x64000091));
    static_assert(!SaveFormat::Accepts(98, 0x64000092));
    static_assert(!SaveFormat::Accepts(97, 0x64000090));
    static_assert(!SaveFormat::Accepts(98, 0x64000090));
    static_assert(!SaveFormat::Accepts(97, 0x64000091));
    static_assert(!SaveFormat::Accepts(96, 0x6400008F));
    static_assert(!SaveFormat::Accepts(97, 0x6400008F));
    static_assert(!SaveFormat::Accepts(96, 0x64000090));
    static_assert(!SaveFormat::Accepts(95, 0x6400008E));
    static_assert(!SaveFormat::Accepts(95, 0x6400008D));
    static_assert(!SaveFormat::Accepts(94, 0x6400008E));
    static_assert(!SaveFormat::Accepts(96, 0x6400008E));
    static_assert(!SaveFormat::Accepts(95, 0x6400008F));
    static_assert(!SaveFormat::Accepts(94, 0x6400008D));
    static_assert(!SaveFormat::Accepts(93, 0x6400008D));
    static_assert(!SaveFormat::Accepts(94, 0x6400008C));
    static_assert(!SaveFormat::Accepts(93, 0x6400008C));
    static_assert(!SaveFormat::Accepts(92, 0x6400008C));
    static_assert(!SaveFormat::Accepts(93, 0x6400008B));
    static_assert(!SaveFormat::Accepts(92, 0x6400008B));
    static_assert(!SaveFormat::Accepts(92, 0x6400008A));
    static_assert(!SaveFormat::Accepts(91, 0x6400008B));
    static_assert(!SaveFormat::Accepts(91, 0x6400008A));
    static_assert(!SaveFormat::Accepts(91, 0x64000089));
    static_assert(!SaveFormat::Accepts(90, 0x6400008A));
    static_assert(!SaveFormat::Accepts(90, 0x64000089));
    static_assert(!SaveFormat::Accepts(89, 0x64000088));
    static_assert(!SaveFormat::Accepts(90, 0x64000088));
    static_assert(!SaveFormat::Accepts(89, 0x64000089));
    static_assert(!SaveFormat::Accepts(88, 0x64000087));
    static_assert(!SaveFormat::Accepts(87, 0x64000086));
    static_assert(!SaveFormat::Accepts(89, 0x64000087));
    static_assert(!SaveFormat::Accepts(88, 0x64000088));
    static_assert(!SaveFormat::Accepts(86, 0x64000085));
    static_assert(!SaveFormat::Accepts(88, 0x64000086));
    static_assert(!SaveFormat::Accepts(87, 0x64000087));
    static_assert(!SaveFormat::Accepts(87, 0x64000085));
    static_assert(!SaveFormat::Accepts(86, 0x64000086));
    static_assert(!SaveFormat::Accepts(85, 0x64000084));
    static_assert(!SaveFormat::Accepts(85, 0x64000085));
    static_assert(!SaveFormat::Accepts(86, 0x64000084));
    static_assert(!SaveFormat::Accepts(84, 0x64000083));
    static_assert(!SaveFormat::Accepts(84, 0x64000082));
    static_assert(!SaveFormat::Accepts(84, 0x64000084));
    static_assert(!SaveFormat::Accepts(83, 0x64000083));
    static_assert(!SaveFormat::Accepts(85, 0x64000083));
    static_assert(!SaveFormat::Accepts(55, 0x64000058));
    static_assert(!SaveFormat::Accepts(78, 0x6400007C));
    static_assert(!SaveFormat::Accepts(78, 0x6400007B));
static_assert(!SaveFormat::Accepts(78, 0x6400007A));
static_assert(!SaveFormat::Accepts(78, 0x64000079));
static_assert(!SaveFormat::Accepts(78, 0x64000078));
static_assert(!SaveFormat::Accepts(78, 0x64000077));
static_assert(!SaveFormat::Accepts(78, 0x64000076));
static_assert(!SaveFormat::Accepts(78, 0x64000075));
static_assert(!SaveFormat::Accepts(78, 0x64000074));
static_assert(!SaveFormat::Accepts(78, 0x64000073));
    static_assert(!SaveFormat::Accepts(78, 0x64000072));
    static_assert(!SaveFormat::Accepts(78, 0x64000071));
    static_assert(!SaveFormat::Accepts(78, 0x64000070));
    static_assert(!SaveFormat::Accepts(77, 0x6400006F));
    static_assert(!SaveFormat::Accepts(79, 0x64000070));
    static_assert(!SaveFormat::Accepts(78, 0x6400007D));
    static_assert(!SaveFormat::Accepts(77, 0x6400007C));
    static_assert(!SaveFormat::Accepts(79, 0x6400007C));
    static_assert(!SaveFormat::Accepts(77, 0x6400007B));
    static_assert(!SaveFormat::Accepts(79, 0x6400007B));
    static_assert(!SaveFormat::Accepts(76, 0x6400006E));
    static_assert(!SaveFormat::Accepts(75, 0x6400006C));
    static_assert(!SaveFormat::Accepts(77, 0x6400006D));
    static_assert(!SaveFormat::Accepts(76, 0x6400006D));
    static_assert(!SaveFormat::Accepts(76, 0x64000070));
    static_assert(!SaveFormat::Accepts(75, 0x6400006F));
    static_assert(!SaveFormat::Accepts(76, 0x6400006F));
    static_assert(!SaveFormat::Accepts(78, 0x6400006F));
    static_assert(!SaveFormat::Accepts(77, 0x64000070));
    static_assert(!SaveFormat::Accepts(75, 0x6400006E));
    static_assert(!SaveFormat::Accepts(77, 0x6400006E));
    static_assert(!SaveFormat::Accepts(74, 0x6400006B));
    static_assert(!SaveFormat::Accepts(75, 0x6400006D));
    static_assert(!SaveFormat::Accepts(76, 0x6400006C));
    static_assert(!SaveFormat::Accepts(73, 0x6400006A));
    static_assert(!SaveFormat::Accepts(74, 0x6400006C));
    static_assert(!SaveFormat::Accepts(75, 0x6400006B));
    static_assert(!SaveFormat::Accepts(74, 0x6400006A));
    static_assert(!SaveFormat::Accepts(73, 0x6400006B));
    static_assert(!SaveFormat::Accepts(72, 0x64000069));
    static_assert(!SaveFormat::Accepts(73, 0x64000069));
    static_assert(!SaveFormat::Accepts(72, 0x6400006A));
    static_assert(!SaveFormat::Accepts(71, 0x64000068));
    static_assert(!SaveFormat::Accepts(70, 0x64000067));
    static_assert(!SaveFormat::Accepts(72, 0x64000068));
    static_assert(!SaveFormat::Accepts(71, 0x64000069));
    static_assert(!SaveFormat::Accepts(69, 0x64000066));
    static_assert(!SaveFormat::Accepts(71, 0x64000067));
    static_assert(!SaveFormat::Accepts(70, 0x64000068));
    static_assert(!SaveFormat::Accepts(68, 0x64000065));
    static_assert(!SaveFormat::Accepts(68, 0x64000066));
    static_assert(!SaveFormat::Accepts(70, 0x64000066));
    static_assert(!SaveFormat::Accepts(69, 0x64000067));
    static_assert(!SaveFormat::Accepts(67, 0x64000064));
    static_assert(!SaveFormat::Accepts(69, 0x64000065));
    static_assert(!SaveFormat::Accepts(67, 0x64000063));
    static_assert(!SaveFormat::Accepts(68, 0x64000064));
    static_assert(!SaveFormat::Accepts(68, 0x64000063));
    static_assert(!SaveFormat::Accepts(67, 0x64000065));
    static_assert(!SaveFormat::Accepts(66, 0x64000062));
    static_assert(!SaveFormat::Accepts(67, 0x64000062));
    static_assert(!SaveFormat::Accepts(66, 0x64000063));
    static_assert(!SaveFormat::Accepts(65, 0x64000061));
    static_assert(!SaveFormat::Accepts(66, 0x64000061));
    static_assert(!SaveFormat::Accepts(65, 0x64000062));
    static_assert(!SaveFormat::Accepts(64, 0x64000060));
    static_assert(!SaveFormat::Accepts(65, 0x64000060));
    static_assert(!SaveFormat::Accepts(64, 0x64000061));
    static_assert(!SaveFormat::Accepts(63, 0x6400005f));
    static_assert(!SaveFormat::Accepts(64, 0x6400005f));
    static_assert(!SaveFormat::Accepts(63, 0x64000060));
    static_assert(!SaveFormat::Accepts(62, 0x6400005f));
    static_assert(!SaveFormat::Accepts(63, 0x6400005e));
    static_assert(!SaveFormat::Accepts(62, 0x6400005e));
    static_assert(!SaveFormat::Accepts(62, 0x6400005d));
    static_assert(!SaveFormat::Accepts(61, 0x6400005e));
    static_assert(!SaveFormat::Accepts(60, 0x6400005c));
    static_assert(!SaveFormat::Accepts(61, 0x6400005c));
    static_assert(!SaveFormat::Accepts(60, 0x6400005d));
    static_assert(!SaveFormat::Accepts(59, 0x6400005b));
    static_assert(!SaveFormat::Accepts(58, 0x6400005a));
    static_assert(!SaveFormat::Accepts(60, 0x6400005b));
    static_assert(!SaveFormat::Accepts(59, 0x6400005c));
    static_assert(!SaveFormat::Accepts(59, 0x6400005a));
    static_assert(!SaveFormat::Accepts(58, 0x6400005b));
    static_assert(!SaveFormat::Accepts(57, 0x64000059));
    static_assert(!SaveFormat::Accepts(56, 0x64000058));
    static_assert(!SaveFormat::Accepts(58, 0x64000059));
    static_assert(!SaveFormat::Accepts(57, 0x6400005a));
    static_assert(!SaveFormat::Accepts(57, 0x64000058));
    static_assert(!SaveFormat::Accepts(56, 0x64000059));
    static_assert(!SaveFormat::Accepts(55, 0x64000057));
    static_assert(!SaveFormat::Accepts(54, 0x64000056));
    static_assert(!SaveFormat::Accepts(55, 0x64000056));
    static_assert(!SaveFormat::Accepts(54, 0x64000057));
    static_assert(!SaveFormat::Accepts(55, 0x64000057));
    static_assert(!SaveFormat::Accepts(54, 0x64000058));
    static_assert(!SaveFormat::Accepts(56, 0x64000058));
    static_assert(!SaveFormat::Accepts(56, 0x64000057));
    static_assert(!SaveFormat::Accepts(56, 0x64000059));
    static_assert(!SaveFormat::Accepts(57, 0x64000058));
    static_assert(!SaveFormat::Accepts(55, 0x64000059));
    static_assert(!SaveFormat::Accepts(54, 0x64000059));
    static_assert(!SaveFormat::Accepts(56, 0x64000059));
    static_assert(!SaveFormat::Accepts(56, 0x6400005A));
    static_assert(!SaveFormat::Accepts(58, 0x6400005B));
    static_assert(!SaveFormat::Accepts(57, 0x6400005A));
    static_assert(!SaveFormat::Accepts(58, 0x6400005A));
    static_assert(!SaveFormat::Accepts(57, 0x6400005B));
    static_assert(!SaveFormat::Accepts(57, 0x64000059));
    static_assert(!SaveFormat::Accepts(56, 0x6400005a));
    static_assert(!SaveFormat::Accepts(55, 0x6400005a));
    static_assert(!SaveFormat::Accepts(44, 0x6400004e));
    static_assert(!SaveFormat::Accepts(44, 0x6400004d));
    static_assert(!SaveFormat::Accepts(44, 0x6400004f));
    static_assert(!SaveFormat::Accepts(53, 0x64000055));
    static_assert(!SaveFormat::Accepts(54, 0x64000055));
    static_assert(!SaveFormat::Accepts(53, 0x64000057));
    static_assert(!SaveFormat::Accepts(52, 0x64000054));
    static_assert(!SaveFormat::Accepts(51, 0x64000053));
    static_assert(!SaveFormat::Accepts(53, 0x64000054));
    static_assert(!SaveFormat::Accepts(52, 0x64000055));
    static_assert(!SaveFormat::Accepts(52, 0x64000053));
    static_assert(!SaveFormat::Accepts(51, 0x64000054));
    static_assert(!SaveFormat::Accepts(50, 0x64000052));
    static_assert(!SaveFormat::Accepts(51, 0x64000052));
    static_assert(!SaveFormat::Accepts(50, 0x64000053));
    static_assert(!SaveFormat::Accepts(49, 0x64000051));
    static_assert(!SaveFormat::Accepts(50, 0x64000051));
    static_assert(!SaveFormat::Accepts(49, 0x64000052));
    static_assert(!SaveFormat::Accepts(48, 0x64000050));
    static_assert(!SaveFormat::Accepts(49, 0x64000050));
    static_assert(!SaveFormat::Accepts(48, 0x64000051));
    static_assert(!SaveFormat::Accepts(47, 0x6400004F));
    static_assert(!SaveFormat::Accepts(48, 0x6400004F));
    static_assert(!SaveFormat::Accepts(47, 0x64000050));
    static_assert(!SaveFormat::Accepts(46, 0x6400004E));
    static_assert(!SaveFormat::Accepts(47, 0x6400004E));
    static_assert(!SaveFormat::Accepts(46, 0x6400004F));
    static_assert(!SaveFormat::Accepts(45, 0x6400004D));
    static_assert(!SaveFormat::Accepts(45, 0x6400004E));
    static_assert(!SaveFormat::Accepts(46, 0x6400004D));
    static_assert(!SaveFormat::Accepts(44, 0x6400004C));
    static_assert(!SaveFormat::Accepts(44, 0x6400004D));
    static_assert(!SaveFormat::Accepts(45, 0x6400004C));
    static_assert(!SaveFormat::Accepts(43, 0x6400004B));
    static_assert(!SaveFormat::Accepts(42, 0x6400004A));
    static_assert(!SaveFormat::Accepts(42, 0x6400004B));
    static_assert(!SaveFormat::Accepts(43, 0x6400004A));
    static_assert(!SaveFormat::Accepts(43, 0x6400004C));
    static_assert(!SaveFormat::Accepts(44, 0x6400004B));
    static_assert(!SaveFormat::Accepts(41, 0x64000049));
    static_assert(!SaveFormat::Accepts(39, 0x64000048));
    static_assert(!SaveFormat::Accepts(39, 0x64000047));
    static_assert(!SaveFormat::Accepts(39, 0x64000049));
    static_assert(!SaveFormat::Accepts(38, 0x64000046));
    static_assert(!SaveFormat::Accepts(38, 0x64000045));
    static_assert(!SaveFormat::Accepts(40, 0x64000047));
    static_assert(!SaveFormat::Accepts(43, 0x6400004d));
    static_assert(!SaveFormat::Accepts(43, 0x6400004c));
    static_assert(!SaveFormat::Accepts(43, 0x6400004e));
    static_assert(!SaveFormat::Accepts(42, 0x6400004c));
    static_assert(!SaveFormat::Accepts(42, 0x6400004b));
    static_assert(!SaveFormat::Accepts(42, 0x6400004a));
    static_assert(!SaveFormat::Accepts(42, 0x64000049));
    static_assert(!SaveFormat::Accepts(42, 0x6400004d));
    static_assert(!SaveFormat::Accepts(41, 0x64000048));
    static_assert(!SaveFormat::Accepts(39, 0x64000046));
    static_assert(!SaveFormat::Accepts(35, 0x64000042));
    static_assert(!SaveFormat::Accepts(32, 0x6400003F));
    static_assert(!SaveFormat::Accepts(37, 0x64000043));
    static_assert(!SaveFormat::Accepts(37, 0x64000044));
    static_assert(!SaveFormat::Accepts(32, 0x6400003E));
    static_assert(!SaveFormat::Accepts(31, 0x6400003F));
    static_assert(!SaveFormat::Accepts(31, 0x6400003D));
    static_assert(!SaveFormat::Accepts(31, 0x6400003E));
    static_assert(!SaveFormat::Accepts(32, 0x6400003D));
    static_assert(!SaveFormat::Accepts(30, 0x6400003C));
    static_assert(!SaveFormat::Accepts(31, 0x6400003C));
    static_assert(!SaveFormat::Accepts(30, 0x6400003D));
    static_assert(!SaveFormat::Accepts(30, 0x6400003B));
    static_assert(!SaveFormat::Accepts(29, 0x6400003B));
    static_assert(!SaveFormat::Accepts(28, 0x6400003B));
    static_assert(!SaveFormat::Accepts(29, 0x6400003A));
    static_assert(!SaveFormat::Accepts(28, 0x6400003A));
    static_assert(!SaveFormat::Accepts(27, 0x6400003B));
	static_assert(!SaveFormat::Accepts(25, 0x64000038));
	static_assert(!SaveFormat::Accepts(24, 0x64000038));
	static_assert(!SaveFormat::Accepts(25, 0x64000037));
	static_assert(!SaveFormat::Accepts(23, 0x64000037));
	static_assert(!SaveFormat::Accepts(22, 0x64000037));
	static_assert(!SaveFormat::Accepts(21, 0x64000035));
	static_assert(!SaveFormat::Accepts(21, 0x64000037));
	static_assert(!SaveFormat::Accepts(22, 0x64000035));
	static_assert(!SaveFormat::Accepts(23, 0x64000036));
	static_assert(!SaveFormat::Accepts(22, 0x64000034));
	static_assert(!SaveFormat::Accepts(20, 0x64000034));
	static_assert(!SaveFormat::Accepts(20, 0x64000035));
	static_assert(!SaveFormat::Accepts(21, 0x64000034));
	static_assert(!SaveFormat::Accepts(19, 0x64000033));
	static_assert(!SaveFormat::Accepts(19, 0x64000034));
	static_assert(!SaveFormat::Accepts(20, 0x64000033));
	static_assert(!SaveFormat::Accepts(18, 0x64000033));
	static_assert(!SaveFormat::Accepts(19, 0x64000032));
	static_assert(!SaveFormat::Accepts(18, 0x64000032));
	static_assert(!SaveFormat::Accepts(17, 0x64000032));
	static_assert(!SaveFormat::Accepts(18, 0x64000031));
	static_assert(!SaveFormat::Accepts(17, 0x64000031));
	static_assert(!SaveFormat::Accepts(16, 0x64000031));
	static_assert(!SaveFormat::Accepts(17, 0x64000030));
	static_assert(!SaveFormat::Accepts(16, 0x64000030));
	static_assert(!SaveFormat::Accepts(15, 0x64000030));
	static_assert(!SaveFormat::Accepts(16, 0x6400002F));
	static_assert(!SaveFormat::Accepts(15, 0x6400002F));
	static_assert(!SaveFormat::Accepts(14, 0x6400002F));
	static_assert(!SaveFormat::Accepts(15, 0x6400002E));
	static_assert(!SaveFormat::Accepts(14, 0x6400002E));
	static_assert(!SaveFormat::Accepts(13, 0x6400002D));
	static_assert(!SaveFormat::Accepts(14, 0x6400002D));
	static_assert(!SaveFormat::Accepts(13, 0x6400002E));
	static_assert(!SaveFormat::Accepts(12, 0x6400002C));
	static_assert(!SaveFormat::Accepts(13, 0x6400002C));
	static_assert(!SaveFormat::Accepts(12, 0x6400002D));
	static_assert(!SaveFormat::Accepts(11, 0x6400002B));
	static_assert(!SaveFormat::Accepts(12, 0x6400002B));
	static_assert(!SaveFormat::Accepts(11, 0x6400002C));
	static_assert(!SaveFormat::Accepts(10, 0x6400002A));
	static_assert(!SaveFormat::Accepts(11, 0x6400002A));
	static_assert(!SaveFormat::Accepts(9, 0x64000029));
	static_assert(!SaveFormat::Accepts(10, 0x64000029));
	static_assert(!SaveFormat::Accepts(8, 0x64000028));
	static_assert(!SaveFormat::Accepts(9, 0x64000028));
	static_assert(!SaveFormat::Accepts(8, 0x64000029));
	static_assert(!SaveFormat::Accepts(7, 0x64000027));
	static_assert(!SaveFormat::Accepts(7, 0x64000028));
	static_assert(!SaveFormat::Accepts(8, 0x64000027));
	static_assert(!SaveFormat::Accepts(6, 0x64000027));
	static_assert(!SaveFormat::Accepts(7, 0x64000026));
	static_assert(!SaveFormat::Accepts(5, 0x64000026));
	static_assert(!SaveFormat::Accepts(7, 0x64000025));
	static_assert(!SaveFormat::Accepts(5, 0x64000025));
	static_assert(!SaveFormat::Accepts(6, 0x64000024));
	static_assert(!SaveFormat::Accepts(1, 178328));
	static_assert(!SaveFormat::Accepts(2, 0x64000001));
	static_assert(!SaveFormat::Accepts(2, 0x64000002));
	Require(manager.Reset() == S_OK, "empty reset");
	void* empty = nullptr;
	Require(manager.Swizzle(&empty) == S_OK && manager.Reset() == S_OK, "null reference");
	for (LONG missing : {1, 20, 100}) {
		void* first = token(10);
		void* last = token(missing);
		manager.Here_I_Am(10, token(0x123400001010ULL));
		manager.Swizzle(&first);
		manager.Swizzle(&last);
		Require(FAILED(manager.Reset()), "missing mapping must fail");
		Require(first == nullptr && last == nullptr, "failure must not publish partial references");
	}
	void* absent = token(5);
	manager.Swizzle(&absent);
	Require(FAILED(manager.Reset()), "empty mapping table must fail");
	manager.Here_I_Am(5, token(99));
	Require(manager.Reset() == S_OK, "mapping-only reset");
	absent = token(5);
	manager.Swizzle(&absent);
	Require(FAILED(manager.Reset()), "mapping-only reset must discard old mappings");
	manager.Here_I_Am(5, token(99));
	manager.Here_I_Am(5, token(100));
	Require(FAILED(manager.Reset()), "conflicting mapping must fail");
    // One bad slot must reject every alias, including an earlier valid request.
    auto checkReference = [&](int requested, int announced, bool allowed) {
        void *alias = token(4), *slot = token(5);
        Require(manager.Request(&alias, RTTI_UNIT) == S_OK &&
            manager.Request(&slot, requested) == S_OK &&
            manager.Announce(4, token(101), RTTI_UNIT) == S_OK &&
            manager.Announce(5, token(102), announced) == S_OK, "register effect references");
        const auto result = manager.Reset();
        Require(allowed ? result == S_OK && alias == token(101) && slot == token(102) :
            result == DISP_E_TYPEMISMATCH && !alias && !slot, "typed effect references publish atomically");
    };
    for (const int kind : {NativeSave::TechnoReference, NativeSave::SceneReference}) {
        for (const auto tag : {RTTI_INFANTRY, RTTI_BUILDING, RTTI_AIRCRAFT, RTTI_UNIT})
            checkReference(kind, tag, true);
        for (const auto tag : {RTTI_CELL, RTTI_TERRAIN, RTTI_ANIM, RTTI_BULLET})
            checkReference(kind, tag, kind == NativeSave::SceneReference);
        checkReference(kind, RTTI_HOUSE, false);
        checkReference(kind, -1, false);
        checkReference(kind, kind, false);
    }
    for (const auto actual : {RTTI_RADSITE, RTTI_LIGHTSOURCE, RTTI_WAYPOINT, RTTI_SUPERWEAPON,
            RTTI_CAPTUREMANAGER, RTTI_SPAWNMANAGER, RTTI_SLAVEMANAGER, RTTI_TEMPORAL}) {
        const int kind = NativeSave::OwnedReference(actual);
        checkReference(kind, actual, true);
        checkReference(kind, RTTI_CELL, false);
        for (bool duplicate : {false, true}) {
            void *first = token(5), *alias = token(5), *second = token(duplicate ? 5 : 7);
            Require(manager.Request(&first, kind) == S_OK && manager.Request(&alias, actual) == S_OK &&
                manager.Request(&second, kind) == S_OK && manager.Announce(7, token(107), actual) == S_OK &&
                manager.Announce(5, token(105), actual) == S_OK, "register exclusive owner pair");
            const auto result = manager.Reset();
            Require(duplicate ? result == STG_E_INVALIDHEADER && !first && !alias && !second :
                result == S_OK && first == token(105) && alias == first && second == token(107),
                "exclusive records may coexist with read-only aliases");
        }
    }
	for (int category : {-1, 7, 8}) {
		void *typed = token(5), *plain = token(5);
		Require(manager.Request(&typed, 7) == S_OK && manager.Swizzle(&plain) == S_OK &&
			manager.Announce(5, token(100), category) == S_OK, "register typed request and alias");
		const auto result = manager.Reset();
		Require(category == 7 ? result == S_OK && typed == token(100) && plain == typed :
			result == DISP_E_TYPEMISMATCH && !typed && !plain, "category checked before publishing either slot");
	}
	manager.Announce(5, token(100), 7);
	manager.Announce(5, token(100), 7);
	Require(manager.Reset() == E_INVALIDARG, "duplicate typed announcement fails even at the same address");
	Require(manager.Swizzle(nullptr) == E_POINTER && FAILED(manager.Reset()), "registration error is latched");
	void* reference = token(5);
	manager.Swizzle(&reference);
	manager.Discard();
	reference = token(77);
	Require(manager.Reset() == S_OK && reference == token(77), "discard must not write stale slots");
	{
		SwizzleManagerClass pending;
		pending.Swizzle(&reference);
		reference = token(77);
	}
	Require(reference == token(77), "destructor must not resolve pending references");
	int firstTarget = 1, secondTarget = 2;
	void* firstID = token(0x100000005ULL);
	void* secondID = token(0x200000005ULL);
	SwizzleID savedID = 0;
	Require(manager.Fetch_Swizzle_ID(firstID, &savedID) == S_OK && savedID == 0x100000005ULL,
		"reference IDs must preserve their high bits");
	manager.Here_I_Am(0x100000005ULL, &firstTarget);
	manager.Here_I_Am(0x200000005ULL, &secondTarget);
	manager.Swizzle(&firstID);
	manager.Swizzle(&secondID);
	Require(manager.Reset() == S_OK && firstID == &firstTarget && secondID == &secondTarget,
		"distinct references sharing low 32 bits must not collide");
	int saveSize = 0;
	Require(manager.Get_Save_Size(&saveSize) == S_OK && saveSize == 8, "reference stream width");
	void* alias = token(7);
	reference = token(7);
	manager.Here_I_Am(7, token(0x123400000077ULL));
	manager.Here_I_Am(7, token(0x123400000077ULL));
	manager.Swizzle(&alias);
	manager.Swizzle(&reference);
	Require(manager.Reset() == S_OK && alias == reference && alias == token(0x123400000077ULL), "alias resolution after failure");
	std::puts("x64 swizzle bounds, aliasing, failure atomicity and discard passed");
	for (int count : {-1, 1048577, 2, 0, 3000}) {
		IStream *stream = nullptr;
		Require(CreateStreamOnHGlobal(nullptr, TRUE, &stream) == S_OK, "create test stream");
		Require(Write_Exact(stream, &count, sizeof(count)) == S_OK, "write count");
		int supplied = count == 2 ? 1 : (count == 3000 ? count : 0);
		void* id = token(0x123400000005ULL);
		for (int i = 0; i < supplied; ++i) Require(Write_Exact(stream, &id, sizeof(id)) == S_OK, "write reference");
		LARGE_INTEGER zero = {};
		stream->Seek(zero, STREAM_SEEK_SET, nullptr);
		DynamicVectorClass<void*> references;
		SwizzleLoadScope scope;
		Swizzler.Here_I_Am(0x123400000005ULL, &firstTarget);
		HRESULT result = Load_Reference_Vector(stream, references);
		stream->Release();
		if (count == 0 || count == 3000) {
			Require(result == S_OK && references.Count() == count, "valid reference vector");
			Require(Swizzler.Reset() == S_OK, "resolve after vector growth");
			for (int i = 0; i < count; ++i) Require(references[i] == &firstTarget, "stable vector slots");
		} else {
			Require(FAILED(result), "reject invalid count or truncated reference vector");
		}
	}
	Require(Read_Exact(nullptr, &savedID, sizeof(savedID)) == E_POINTER, "null input stream");
	Require(Swizzler.Reset() == S_OK, "load scope leaves no pending requests");
	std::puts("x64 reference stream truncation, count bounds and load cleanup passed");
	struct Node { Node *next; int value; };
	Node first{}, second{};
	first = {&second, 21}; second = {&first, 34};
	IStreamPtr graph;
	Require(CreateStreamOnHGlobal(nullptr, TRUE, &graph) == S_OK, "graph stream");
	Require(Write_Native_Object(graph, &first, sizeof(first)) == S_OK, "write first object");
	Require(Write_Native_Object(graph, &second, sizeof(second)) == S_OK, "write second object");
	LARGE_INTEGER start{}; graph->Seek(start, STREAM_SEEK_SET, nullptr);
	Node restoredFirst{}, restoredSecond{};
	{
		SwizzleLoadScope scope;
		Require(Read_Native_Object(graph, &restoredFirst, sizeof(Node)) == S_OK, "read first object");
		Require(Read_Native_Object(graph, &restoredSecond, sizeof(Node)) == S_OK, "read second object");
		Swizzle_Pointer(&restoredFirst.next); Swizzle_Pointer(&restoredSecond.next);
		Require(Swizzler.Reset() == S_OK && restoredFirst.next == &restoredSecond && restoredSecond.next == &restoredFirst,
			"cyclic references restored at new addresses");
		Require(restoredFirst.value == 21 && restoredSecond.value == 34, "object scalar roundtrip");
	}
	for (ULONG size = 0; size < sizeof(SwizzleID) + sizeof(Node); ++size) {
		IStreamPtr shortStream;
		Require(CreateStreamOnHGlobal(nullptr, TRUE, &shortStream) == S_OK, "truncated object stream");
		Write_Native_Object(shortStream, &first, sizeof(Node));
		ULARGE_INTEGER cut{}; cut.QuadPart = size; shortStream->SetSize(cut);
		shortStream->Seek(start, STREAM_SEEK_SET, nullptr);
		Node sentinel{nullptr, 99}; SwizzleLoadScope scope;
		Require(FAILED(Read_Native_Object(shortStream, &sentinel, sizeof(Node))) && sentinel.next == nullptr && sentinel.value == 99,
			"incomplete record leaves destination untouched");
	}
	std::puts("native x64 object records: cyclic references and every truncated prefix passed");
}
