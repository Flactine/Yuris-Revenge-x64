// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "cstream.h"
#include "lzo.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "lzo1x.h"
#include "persistence/lzo_decode.h"
#include "persistence/save_stream.h"
#include "game/save_cost.h"
#include "game/cpu_pair.h"
#include <limits>
#include <memory>
#include <new>

namespace {
constexpr unsigned int SaveCompressedCapacity = CStreamClass::BUFFER_SIZE + CStreamClass::BUFFER_SIZE / 16 + 67;

struct SaveBlockHeader {
	unsigned int compressed;
	unsigned int uncompressed;
};

HRESULT ReadEncoded(IStream *stream, SaveBlockHeader &header, void *encoded, ULONGLONG remaining)
{
	if (remaining < sizeof(header)) return STG_E_READFAULT;
	ULONG read = 0;
	HRESULT result = stream->Read(&header, sizeof(header), &read);
	if (FAILED(result)) return result;
	if (read != sizeof(header)) return STG_E_READFAULT;
	if (!header.compressed || header.compressed > SaveCompressedCapacity ||
		!header.uncompressed || header.uncompressed > CStreamClass::BUFFER_SIZE) {
		return STG_E_INVALIDHEADER;
	}
	if (header.compressed > remaining - sizeof(header)) return STG_E_READFAULT;

	result = stream->Read(encoded, header.compressed, &read);
	if (FAILED(result)) return result;
	return read == header.compressed ? S_OK : STG_E_READFAULT;
}

HRESULT DecodeBlock(const SaveBlockHeader &header, const void *encoded, void *decoded) noexcept
{
	const int size = SaveLZO::Decode({static_cast<const lzo_byte *>(encoded), header.compressed},
		{static_cast<lzo_byte *>(decoded), header.uncompressed});
	return size == static_cast<int>(header.uncompressed) ? S_OK : STG_E_READFAULT;
}

HRESULT ReadSaveBlock(IStream *stream, SaveBlockHeader &header, void *encoded, void *decoded)
{
	FrameCost::FileTimer cost(FrameCost::FileStage::Read);
	HRESULT result = ReadEncoded(stream, header, encoded, (std::numeric_limits<ULONGLONG>::max)());
	if (FAILED(result)) return result;
	cost.Next(FrameCost::FileStage::Decode);
	result = DecodeBlock(header, encoded, decoded);
	if (FrameCost::fileSample && SUCCEEDED(result)) ++FrameCost::fileSample->decoded;
	return result;
}

struct PreflightBlock {
	SaveBlockHeader header;
	lzo_byte encoded[SaveCompressedCapacity];
	lzo_byte decoded[CStreamClass::BUFFER_SIZE];

	HRESULT Read(IStream *stream, ULONGLONG &remaining)
	{
		const HRESULT result = ReadEncoded(stream, header, encoded, remaining);
		if (SUCCEEDED(result)) remaining -= sizeof(header) + header.compressed;
		return result;
	}
	HRESULT Decode() noexcept { return DecodeBlock(header, encoded, decoded); }
};
}

HRESULT NativeSave::ValidateCompressedContents(IStream *stream, bool allowParallel)
{
	STATSTG stats{};
	HRESULT result = stream->Stat(&stats, STATFLAG_NONAME);
	if (FAILED(result)) return result;
	if (!stats.cbSize.QuadPart) return STG_E_INVALIDHEADER;

	LARGE_INTEGER start{};
	result = stream->Seek(start, STREAM_SEEK_SET, nullptr);
	if (FAILED(result)) return result;

	const std::unique_ptr<PreflightBlock> first(new (std::nothrow) PreflightBlock);
	if (!first) return E_OUTOFMEMORY;

	// A short stream cannot amortize worker startup. The second slot and the
	// worker are optional, private to this one preflight and reused across pairs.
	ULONGLONG remaining = stats.cbSize.QuadPart;
	const std::unique_ptr<PreflightBlock> second(allowParallel && remaining >= 1024 * 1024
		? new (std::nothrow) PreflightBlock : nullptr);
	YR::Cpu::Pair pair(second != nullptr);

	// Visit each encoded block exactly once. Keep COM and timing on the caller.
	// A pair shares one wakeup and one wall-clock interval including its wait.
	while (remaining != 0) {
		FrameCost::FileTimer cost(FrameCost::FileStage::PreflightRead);
		result = first->Read(stream, remaining);
		if (FAILED(result)) return result;
		const bool paired = pair.Enabled() && remaining && first->header.uncompressed == CStreamClass::BUFFER_SIZE;
		HRESULT next = paired ? second->Read(stream, remaining) : S_OK;
		cost.Next(FrameCost::FileStage::PreflightDecode);
		if (paired && SUCCEEDED(next)) {
			pair.Run([&]() noexcept { result = first->Decode(); },
				[&]() noexcept { next = second->Decode(); });
		} else {
			result = first->Decode();
		}

		// An earlier decode error takes precedence even if reading ahead failed.
		if (FAILED(result)) return result;
		if (FrameCost::fileSample) ++FrameCost::fileSample->checked;
		if (FAILED(next)) return next;
		if (paired && FrameCost::fileSample) ++FrameCost::fileSample->checked;
	}

	return stream->Seek(start, STREAM_SEEK_SET, nullptr);
}
#endif

extern ULONG COMRefCount;

// FUNCTION: GAMEMD 0x004A2820
CStreamClass::CStreamClass(void) :
	StreamPtr(NULL),
	RefCount(0),
	IsReading(false),
	IsWriting(false),
	CurOffset(0),
	DataBuffer(new unsigned char[BUFFER_SIZE]),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	StreamBuffer(new unsigned char[SaveCompressedCapacity]),
	LZODictionary(new unsigned char[LZO1X_MEM_COMPRESS]())
#else
	StreamBuffer(new unsigned char[BUFFER_SIZE]),
	LZODictionary(new unsigned char[BUFFER_SIZE])
#endif
{
	BlockHead.CompSize = BUFFER_SIZE - 1;
}

// FUNCTION: GAMEMD 0x004A2880
CStreamClass::~CStreamClass(void)
{
	IUnknown **unk = NULL;
	if (StreamPtr) {
		Unlink_Stream(unk);
	}

	delete [] LZODictionary;
	LZODictionary = NULL;
	delete [] DataBuffer;
	DataBuffer = NULL;
	delete [] StreamBuffer;
	StreamBuffer = NULL;
}

// FUNCTION: GAMEMD 0x004A2930
ULONG CStreamClass::AddRef(void)
{
	COMRefCount++;
	return(InterlockedIncrement(&RefCount));
}

// FUNCTION: GAMEMD 0x004A2950
ULONG CStreamClass::Release(void)
{
	COMRefCount--;
	ULONG i = InterlockedDecrement(&RefCount);

	if (i == 0) {
		delete this;
	}

	return(i);
}

// FUNCTION: GAMEMD 0x004A2990
LONG CStreamClass::QueryInterface(REFIID riid, LPVOID * ppvObject)
{
	if (ppvObject == NULL) {
		return(E_POINTER);
	}

	*ppvObject = NULL;
	if (riid == IID_IUnknown) {
		*ppvObject = this;
	}
	if (riid == IID_IStream) {
		*ppvObject = (IStream *)this;
	}
	if (riid == IID_ILinkStream) {
		*ppvObject = (ILinkStream *)this;
	}
	if (*ppvObject == NULL) {
		return(E_NOINTERFACE);
	}
	this->AddRef();
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004A2A20
HRESULT CStreamClass::Link_Stream(IUnknown *stream)
{
	if (stream == NULL) {
		return(E_POINTER);
	}

	if (StreamPtr != NULL) {
		return(E_FAIL);
	}

	HRESULT hr = stream->QueryInterface(__uuidof(IStream), (void **)&stream);
	if (FAILED(hr)) {
		StreamPtr.Attach(NULL, false);
	} else {
		StreamPtr.Attach((IStream *)stream, false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SUCCEEDED(hr)) {
		IsReading = IsWriting = false;
		CurOffset = 0;
		BlockHead = {};
		StreamStatus = S_OK;
	}
#else
	if (FAILED(hr) && (hr != E_NOINTERFACE)) {
		_com_issue_error(hr);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return hr;
#else
	return(S_OK);
#endif
}

// FUNCTION: GAMEMD 0x004A2AB0
HRESULT CStreamClass::Unlink_Stream(IUnknown **stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (stream) *stream = nullptr;
	if (!StreamPtr) return E_FAIL;
	HRESULT result = StreamStatus;
	if (SUCCEEDED(result) && IsWriting) result = Commit(0);
	if (SUCCEEDED(result) && stream) {
		StreamPtr->AddRef();
		*stream = StreamPtr;
	}
	StreamPtr.Release();
	IsReading = IsWriting = false;
	CurOffset = 0;
	return result;
#else
	Compress();

	if (StreamPtr == NULL) {
		return(E_FAIL);
	}

	if (stream != NULL) {
		StreamPtr->AddRef();
		*stream = StreamPtr;
	}

	HRESULT hr = StreamPtr->Commit(0);
	if (SUCCEEDED(hr)) {
		StreamPtr.Release();
	} else {
		return(hr);
	}

	return(S_OK);
#endif
}

// FUNCTION: GAMEMD 0x004A2B60
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT CStreamClass::Read(void *pv, ULONG cb, ULONG *pcbRead)
{
	if (pcbRead) *pcbRead = 0;
	if (FAILED(StreamStatus)) return StreamStatus;
	HRESULT result = Read_Bytes(pv, cb, pcbRead);
	if (FAILED(result)) StreamStatus = result;
	return result;
}

HRESULT CStreamClass::Read_Bytes(void *pv, ULONG cb, ULONG *pcbRead)
#else
HRESULT CStreamClass::Read(void *pv, ULONG cb, ULONG *pcbRead)
#endif
{
	int read_size;
	int left;

	read_size = cb;
	left = cb;

	if (pv == NULL) {
		return(E_POINTER);
	}

	if (read_size < 0) {
		return(E_INVALIDARG);
	}

	if (StreamPtr == NULL) {
		return(E_FAIL);
	}

	if (IsWriting) {
		return(E_FAIL);
	}

	IsReading = true;

	if (pcbRead != NULL) {
		*pcbRead = 0;
	}

	while (left > 0) {
		int offset = CurOffset;
		if (offset > 0) {
			int len = left;
			if (left >= offset) {
				len = CurOffset;
			}
			memmove(pv, (char *)DataBuffer + BlockHead.UncompSize - offset, len);
			pv = (char *)pv + len;
			left -= len;
			CurOffset -= len;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (pcbRead) *pcbRead += len;
#endif
		}

		if (left == 0) {
			break;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SaveBlockHeader header;
		HRESULT result = ReadSaveBlock(StreamPtr, header, StreamBuffer, DataBuffer);
		if (FAILED(result)) return result;
		BlockHead.CompSize = header.compressed;
		BlockHead.UncompSize = header.uncompressed;
#else
		ULONG read = 0;

		HRESULT hr = StreamPtr->Read(&BlockHead, sizeof(BlockHead), &read);
		if (FAILED(hr)) {
			return(hr);
		}

		if (read != sizeof(BlockHead)) {
			return(E_FAIL);
		}

		hr = StreamPtr->Read(StreamBuffer, BlockHead.CompSize, &read);
		if (FAILED(hr)) {
			return(hr);
		}

		unsigned int inlen = BlockHead.CompSize;
		if (read != inlen) {
			return(E_FAIL);
		}
		lzo_byte *out = (lzo_byte *)DataBuffer;
		lzo_byte *in = (lzo_byte *)StreamBuffer;
		unsigned int out_len = BUFFER_SIZE;
		lzo1x_decompress(in, inlen, out, &out_len, 0);
#endif
		CurOffset = BlockHead.UncompSize;
	}

	if (pcbRead != NULL) {
		*pcbRead = read_size;
	}

	return(S_OK);
}

// FUNCTION: GAMEMD 0x004A2CD0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT CStreamClass::Write(const void *pv, ULONG cb, ULONG *pcbWritten)
{
	if (pcbWritten) *pcbWritten = 0;
	if (FAILED(StreamStatus)) return StreamStatus;
	HRESULT result = Write_Bytes(pv, cb, pcbWritten);
	if (FAILED(result)) StreamStatus = result;
	return result;
}

HRESULT CStreamClass::Write_Bytes(const void *pv, ULONG cb, ULONG *pcbWritten)
#else
HRESULT CStreamClass::Write(const void *pv, ULONG cb, ULONG *pcbWritten)
#endif
{
	unsigned char *ptr;
	int write_size;
	int left;
	int result;
	int temp_size;

	ptr = (unsigned char *)pv;
	left = cb;

	if (pv == NULL) {
		return(E_POINTER);
	}

	if ((int)cb < 0) {
		return(E_INVALIDARG);
	}

	if (StreamPtr == NULL) {
		return(E_FAIL);
	}

	if (IsReading) {
		return(E_FAIL);
	}

	IsWriting = true;

	if (cb != 0) {
		if (pcbWritten != NULL) {
			*pcbWritten = 0;
		}

		int offset = CurOffset;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FrameCost::fileSample) FrameCost::fileSample->CountWrite((cb + unsigned(offset)) / BUFFER_SIZE);
#endif
		if (offset > 0) {
			write_size = cb;
			if (write_size >= BUFFER_SIZE - offset) {
				write_size = BUFFER_SIZE - offset;
			}

			memmove((unsigned char *)DataBuffer + CurOffset, ptr, write_size);
			temp_size = write_size + CurOffset;

			ptr += write_size;
			left -= write_size;
			CurOffset = temp_size;

			if (CurOffset == BUFFER_SIZE) {
				result = Compress(DataBuffer, CurOffset);
				if (result < 0) {
					return(result);
				}
				CurOffset = 0;
			}

		}
		while (left >= BUFFER_SIZE) {
			result = Compress(ptr, BUFFER_SIZE);
			if (result < 0) {
				return(result);
			}
			left -= BUFFER_SIZE;
			ptr += BUFFER_SIZE;
		}

		if (left > 0) {
			memmove((unsigned char *)DataBuffer, ptr, left);
			CurOffset = left;
		}

		if (pcbWritten) {
			*pcbWritten = cb;
		}
	}

	return(S_OK);
}

// FUNCTION: GAMEMD 0x004A2E00
HRESULT CStreamClass::Seek(LARGE_INTEGER dlibMove, DWORD dwOrigin, ULARGE_INTEGER *plibNewPosition)
{
	if (IsReading || IsWriting) {
		return(E_FAIL);
	}

	return(StreamPtr->Seek(dlibMove, dwOrigin, plibNewPosition));
}

// FUNCTION: GAMEMD 0x004A2E50
HRESULT CStreamClass::SetSize(ULARGE_INTEGER libNewSize)
{
	if (IsReading || IsWriting) {
		return(E_FAIL);
	}

	return(StreamPtr->SetSize(libNewSize));
}

// FUNCTION: GAMEMD 0x004A2EA0
HRESULT CStreamClass::CopyTo(IStream *pstm, ULARGE_INTEGER cb, ULARGE_INTEGER *pcbRead, ULARGE_INTEGER *pcbWritten)
{
	return(StreamPtr->CopyTo(pstm, cb, pcbRead, pcbWritten));
}

// FUNCTION: GAMEMD 0x004A2EE0
HRESULT CStreamClass::Commit(DWORD grfCommitFlags)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(StreamStatus)) return StreamStatus;
	if (!StreamPtr) return E_FAIL;
	HRESULT result = Compress();
	if (FAILED(result)) return result;
	result = StreamPtr->Commit(grfCommitFlags);
	if (FAILED(result)) StreamStatus = result;
	return result;
#else
	return(StreamPtr->Commit(grfCommitFlags));
#endif
}

// FUNCTION: GAMEMD 0x004A2F10
HRESULT CStreamClass::Revert(void)
{
	return(StreamPtr->Revert());
}

// FUNCTION: GAMEMD 0x004A2F40
HRESULT CStreamClass::LockRegion(ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType)
{
	return(StreamPtr->LockRegion(libOffset, cb, dwLockType));
}

// FUNCTION: GAMEMD 0x004A2F80
HRESULT CStreamClass::UnlockRegion(ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType)
{
	return(StreamPtr->UnlockRegion(libOffset, cb, dwLockType));
}

// FUNCTION: GAMEMD 0x004A2FC0
HRESULT CStreamClass::Stat(STATSTG *pstatstg, DWORD grfStatFlag)
{
	return(StreamPtr->Stat(pstatstg, grfStatFlag));
}

// FUNCTION: GAMEMD 0x004A2FF0
HRESULT CStreamClass::Clone(IStream **ppstm)
{
	return(StreamPtr->Clone(ppstm));
}

// FUNCTION: GAMEMD 0x004A3020
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT CStreamClass::Compress(void *in_buffer, ULONG length)
{
	if (FAILED(StreamStatus)) return StreamStatus;
	HRESULT result = Compress_Block(in_buffer, length);
	if (FAILED(result)) StreamStatus = result;
	return result;
}

HRESULT CStreamClass::Compress_Block(void *in_buffer, ULONG length)
#else
HRESULT CStreamClass::Compress(void *in_buffer, ULONG length)
#endif
{
	HRESULT hr;
	unsigned int out_len = length;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!StreamPtr || !in_buffer || !length || length > BUFFER_SIZE) return E_INVALIDARG;
	FrameCost::FileTimer cost(FrameCost::FileStage::Compress);
	std::memset(LZODictionary, 0, LZO1X_MEM_COMPRESS);
	if (lzo1x_1_compress(static_cast<lzo_byte *>(in_buffer), length,
		static_cast<lzo_byte *>(StreamBuffer), &out_len, LZODictionary) != LZO_E_OK ||
		out_len > SaveCompressedCapacity) return STG_E_WRITEFAULT;
	BlockHead.UncompSize = length;
	if (FrameCost::fileSample) ++FrameCost::fileSample->compressed;
	cost.Next(FrameCost::FileStage::Write);
#else
	lzo1x_1_compress((lzo_byte *)in_buffer, length, (lzo_byte *)StreamBuffer, &out_len, (lzo_byte *)LZODictionary);
	BlockHead.UncompSize = BUFFER_SIZE;
#endif
	length = 0;
	BlockHead.CompSize = out_len;

	hr = StreamPtr->Write(&BlockHead, sizeof(BlockHead), &length);

	if (SUCCEEDED(hr)) {
		if (length != sizeof(BlockHead)) {
			return(E_FAIL);
		}

		hr = StreamPtr->Write(StreamBuffer, out_len, &length);
		if (SUCCEEDED(hr)) {
			hr = length != out_len ? (unsigned int)E_FAIL : 0;
		}
	}

	return(hr);
}

// FUNCTION: GAMEMD 0x004A30E0
HRESULT CStreamClass::Compress(void)
{
	if (IsWriting && CurOffset > 0) {
		if (StreamPtr == NULL) {
			return(E_FAIL);
		}
		if (CurOffset > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			HRESULT result = Compress(DataBuffer, CurOffset);
			if (SUCCEEDED(result)) CurOffset = 0;
			return result;
#else
			return(Compress(DataBuffer, CurOffset));
#endif
		}
	}
	return(S_OK);
}

// SYNTHETIC: GAMEMD 0x004A3110
// ??_GCStreamClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004A31F0
// ??8?$_com_ptr_t@V?$_com_IIID@UIStream@@$1?_GUID_0000000c_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@QAE_NH@Z

// FUNCTION: GAMEMD 0x004A3220
// CStreamClass::QueryInterface

// FUNCTION: GAMEMD 0x004A3230
// CStreamClass::AddRef

// FUNCTION: GAMEMD 0x004A3240
// CStreamClass::Release
