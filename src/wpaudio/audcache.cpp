// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#include "always.h"
#include "audcache.h"
#include <string.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/frame_cost.h"
#include <algorithm>
#include <vector>

namespace {
// Only AudioCacheCreate owns this runtime object. IDs are dense across the
// sorted BAG and appended loose WAVs. Keep LRU order independent of lookup.
struct IndexedAudioCache final : AudioCache {
	std::vector<AudioCacheItem *> byId;
	int pages;
};
struct SampleMiss {
	int id;
	long long start = FrameCost::active ? FrameCost::Now() : 0;
	bool loaded = false;
	~SampleMiss() {
		if (!loaded) FrameCost::Add(FrameCost::AudioFailures);
		if (start) FrameCost::RecordAudioMiss(id, start);
	}
};
}
#endif

// FUNCTION: GAMEMD 0x004019E0
AudioCache * __fastcall AudioCacheCreate(AudioIDXData * bag, int cacheSize, int maxItems, int frameSize)
{
	AudioCache * cache;
	int frameBytes;
	int pages;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	cache = new IndexedAudioCache{};
#else
	cache = new AudioCache;
	memset(cache, 0, sizeof(AudioCache));
#endif

	cache->bag = bag;
	cache->frameSize = frameSize;
	frameBytes = sizeof(AudioFrame) + frameSize;
	pages = cacheSize / frameBytes;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	static_cast<IndexedAudioCache *>(cache)->pages = pages;
#endif
	cache->framePool = MemoryPoolCreate(pages, frameBytes);
	cache->itemPool = MemoryPoolCreate(maxItems, sizeof(AudioCacheItem));
	ListInit(&cache->items);

	if (!cache->framePool || !cache->itemPool) {
		AudioCacheDestroy(cache);
		cache = 0;
	}
	return cache;
}

// FUNCTION: GAMEMD 0x00401B00
void __fastcall AudioCacheDestroy(AudioCache * cache)
{
	AudioCacheItem * item;

	while ((item = (AudioCacheItem *)ListNodeNext(&cache->items))) {
		AudioCacheItemFree(item);
	}
	if (cache->framePool) {
		MemoryPoolDestroy(cache->framePool);
	}
	if (cache->itemPool) {
		MemoryPoolDestroy(cache->itemPool);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	delete static_cast<IndexedAudioCache *>(cache);
#else
	delete cache;
#endif
}

// FUNCTION: GAMEMD 0x00401BB0
AudioCacheItem * __fastcall AudioCacheGetItem(AudioCache * cache, int id)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto &slots = static_cast<IndexedAudioCache *>(cache)->byId;
	return static_cast<size_t>(id) < slots.size() ? slots[id] : nullptr;
#else
	AudioCacheItem * item;
	AudioCacheItem * head;

	item = head = (AudioCacheItem *)&cache->items;
	while ((item = (AudioCacheItem *)item->nd.next) != head) {
		if (item->id == id && item->valid) {
			return item;
		}
	}
	return 0;
#endif
}

// FUNCTION: GAMEMD 0x00401BE0
void __fastcall AudioCacheInvalidate(AudioCache * cache)
{
	AudioCacheItem * item;
	AudioCacheItem * head;

	item = head = (AudioCacheItem *)&cache->items;
	while ((item = (AudioCacheItem *)item->nd.next) != head) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		static_cast<IndexedAudioCache *>(cache)->byId[item->id] = nullptr;
#endif
		item->valid = 0;
	}
}

// FUNCTION: GAMEMD 0x00401C00
AudioCacheItem * __fastcall AudioCacheLoadItem(AudioCache * cache, int id)
{
	AudioCacheItem * item;
	int error;

	if ((item = AudioCacheGetItem(cache, id))) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		FrameCost::Add(FrameCost::AudioHits);
		if (cache->items.next == &item->nd) return item;
#endif
		ListNodeRemove(&item->nd);
		ListNodeAppend(&cache->items, &item->nd);
		return item;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SampleMiss miss{id};
	auto &indexed = *static_cast<IndexedAudioCache *>(cache);
#endif
	if (cache->bag->OpenSample(id)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Reject an impossible request before it ejects every unlocked sound.
		const int size = cache->bag->CurrentSampleSize;
		if (size <= 0 || (size - 1) / cache->frameSize >= indexed.pages) {
			cache->bag->ClearCurrentSample();
			return nullptr;
		}
		// Grow only after the bank has validated the ID, never on a cache hit.
		if (static_cast<size_t>(id) >= indexed.byId.size()) {
			indexed.byId.resize((std::max)(size_t(cache->bag->SampleCount), size_t(id) + 256));
		}
#endif
		item = (AudioCacheItem *)MemoryPoolGetItem(cache->itemPool);
		if (!item) {
			AudioCacheFreeOldestItem(cache);
			item = (AudioCacheItem *)MemoryPoolGetItem(cache->itemPool);
			if (!item) {
				cache->bag->ClearCurrentSample();
				return 0;
			}
		}

		item->id = id;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		item->valid = 0;
#endif
		item->cache = cache;
		ListNodeInit(&item->nd);
		LockInit(&item->lock);
		AudioSampleInit(&item->sample);
		AudioFormatInit(&item->format);
		item->sample.Format = &item->format;

		error = 0;
		{
			int bytesToTransfer;
			int bytes;
			int bytesTransfered;

			bytesToTransfer = cache->bag->CurrentSampleSize;
			while (bytesToTransfer) {
				AudioFrame * frame;
				void * data;

				if ((bytes = cache->frameSize) > bytesToTransfer) {
					bytes = bytesToTransfer;
				}

				while (!(frame = (AudioFrame *)MemoryPoolGetItem(cache->framePool))) {
					if (!AudioCacheFreeOldestItem(cache)) {
						break;
					}
				}
				if (!frame) {
					error = 1;
					break;
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				data = frame + 1;
#else
				data = (void *)((unsigned)frame + sizeof(AudioFrame));
#endif
				AudioFrameInit(frame, data, bytes);
				AudioSampleAddFrame(&item->sample, frame);
				bytesTransfered = cache->bag->ReadSample(data, bytes);
				if (bytesTransfered != bytes) {
					error = 1;
					break;
				}
				bytesToTransfer -= bytesTransfered;
			}
		}

		if (!error) {
			cache->bag->GetSampleInformation(item->id, &item->format);
			ListNodeAppend(&cache->items, &item->nd);
			item->valid = 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			indexed.byId[id] = item;
			miss.loaded = true;
#endif
			cache->bag->ClearCurrentSample();
			return item;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		cache->bag->ClearCurrentSample();
#endif
		AudioCacheItemFree(item);
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00401EF0
int __fastcall AudioCacheFreeOldestItem(AudioCache * cache)
{
	AudioCacheItem * item;

	item = (AudioCacheItem *)ListNodePrev(&cache->items);
	while (item) {
		if (!AudioCacheItemInUse(item)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			FrameCost::Add(FrameCost::AudioEvictions);
#endif
			AudioCacheItemFree(item);
			return 1;
		}
		item = (AudioCacheItem *)ListNodePrev((ListNode *)item);
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00401F80
void __fastcall AudioCacheItemLock(AudioCacheItem * item)
{
	LockAcquire(&item->lock);
}

// FUNCTION: GAMEMD 0x00401F90
void __fastcall AudioCacheItemUnlock(AudioCacheItem * item)
{
	LockRelease(&item->lock);
}

// FUNCTION: GAMEMD 0x00401FB0
int __fastcall AudioCacheItemInUse(AudioCacheItem * item)
{
	return item->lock.count;
}

// FUNCTION: GAMEMD 0x00401FC0
void __fastcall AudioCacheItemFree(AudioCacheItem * item)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A locked invalidated item can outlive its replacement with the same ID.
	if (item->valid) {
		static_cast<IndexedAudioCache *>(item->cache)->byId[item->id] = nullptr;
	}
#endif
	if (ListNodeInList(&item->nd)) {
		ListNodeRemove(&item->nd);
	}

	{
		AudioFrame * frame;

		while ((frame = (AudioFrame *)ListNodeNext(&item->sample.Frames))) {
			ListNodeRemove(&frame->nd);
			AudioFrameDeinit(frame);
			MemoryPoolReturnItem(item->cache->framePool, frame);
		}
	}

	AudioSampleDeinit(&item->sample);
	MemoryPoolReturnItem(item->cache->itemPool, item);
}

// FUNCTION: GAMEMD 0x00402020
int __fastcall AudioCacheItemId(AudioCacheItem * item)
{
	return item->id;
}

// FUNCTION: GAMEMD 0x00402030
AudioSample * __fastcall AudioCacheItemSample(AudioCacheItem * item)
{
	return &item->sample;
}
