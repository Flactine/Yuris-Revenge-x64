// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_LOOSE_ASSETS_SERVICE "yr.loose.assets"
#pragma pack(push,8)
typedef int32_t (__cdecl *YR_LooseNameV1)(void*,const char*);
typedef struct YR_LooseAssetsV1 {
    uint32_t struct_size;
    // Synchronous only. Strings expire on return. The host copies each
    // accepted basename. Zero cancels the replacement, including on error.
    int32_t (__cdecl *parse)(const char* names,void* destination,YR_LooseNameV1 append);
} YR_LooseAssetsV1;
// Optional read-only art and passive data. All buffers expire on return.
// begin(nullptr) closes archives. read returns bytes written or zero.
typedef struct YR_ArchiveAssetsV1 {
    YR_LooseAssetsV1 base;
    int32_t (__cdecl *begin)(const uint16_t* directory);
    int32_t (__cdecl *read)(const char* path,uint8_t* dst,uint32_t capacity);
} YR_ArchiveAssetsV1;
// Optional, read-only. True only for an indexed asset whose package policy
// takes precedence over a loose override. All paths expire on return.
typedef struct YR_ArchivePriorityV1 {
    YR_ArchiveAssetsV1 base;
    int32_t (__cdecl *preferred)(const char* path);
} YR_ArchivePriorityV1;
// Synchronous, loaded archive order (highest first). Bytes are valid only
// for this call. The provider must own any accepted assets until begin().
typedef struct YR_ArchiveMountV1 {
    YR_ArchivePriorityV1 base;
    int32_t (__cdecl *mount_zip)(const uint8_t* data,uint32_t bytes);
} YR_ArchiveMountV1;
// Optional file lookup for read-only art and passive data. No writes,
// extraction paths or retained destination buffers cross this interface.
// size returns zero when the key is missing. read remains exact or zero.
typedef struct YR_ArchiveFilesV1 {
    YR_ArchiveMountV1 base;
    int32_t (__cdecl *size)(const char* path);
} YR_ArchiveFilesV1;
#pragma pack(pop)
