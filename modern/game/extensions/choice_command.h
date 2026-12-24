// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>
namespace GameExtensions::ChoiceCommand {
// Little-endian x64. Only the selected ID is copied, never a provider pointer.
inline uint32_t Encode(uint8_t (&bytes)[64],int index,int32_t level,const char* id) {
    if (unsigned(index)>=4096 || level<0 || !id || !*id) return 0;
    const auto length=strnlen(id,59);
    if (length>58) return 0;
    const uint16_t item=uint16_t(index);
    std::memcpy(bytes,&item,2);
    std::memcpy(bytes+2,&level,4);
    std::memcpy(bytes+6,id,length);
    return uint32_t(6+length);
}
struct Selection {
    uint16_t index{};
    int32_t level{};
    const uint8_t* name{};
    uint32_t length{};
    bool read(const uint8_t* bytes,uint32_t n) {
        name=nullptr;
        if (!bytes || n<7 || n>64) return false;
        std::memcpy(&index,bytes,2);
        std::memcpy(&level,bytes+2,4);
        if (index>=4096 || level<0) return false;
        name=bytes+6;
        length=n-6;
        return true;
    }
    bool matches(const char* id,int current) const {
        return name && id && current==level && strnlen(id,59)==length && !std::memcmp(id,name,length);
    }
};
}
