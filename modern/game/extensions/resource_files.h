// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#define YR_RESOURCE_FILES_SERVICE "yr.resource.files"
#define YR_RESOURCE_LIMIT (512 * 1024 * 1024)
#pragma pack(push,8)
// Service v1. Synchronous game-thread calls; no borrowed buffers retained.
// begin(nullptr) resets. UTF-16 root, UTF-8 relative names. Missing = 0.
// read copies a whole verified entry or returns 0, never a partial result.
typedef struct YR_ResourceFilesV1 {
    uint32_t struct_size;
    int32_t (__cdecl *begin)(const uint16_t* root);
    int32_t (__cdecl *size)(const char* path);
    int32_t (__cdecl *read)(const char* path,uint8_t* dst,uint32_t capacity);
} YR_ResourceFilesV1;
#pragma pack(pop)
