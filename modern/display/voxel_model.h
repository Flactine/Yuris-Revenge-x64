// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

namespace YR::Display {

// A load is a distinct generation, even for equal filenames or bytes.
// FileClass supplies no author grant. No generation can authorize disk I/O.
class VoxelModel final {
public:
    static constexpr bool AllowsDiskCache = false;

    // The loader writes directly into the final allocation. DX11 reads
    // whole words, but padding must never be addressable by VXL offsets.
    template<class Reader>
    static std::shared_ptr<const VoxelModel> Read(unsigned size, Reader read)
    {
        if (!size) return {};
        const auto padded = (std::size_t(size) + 3) & ~std::size_t(3);
        auto columns = std::make_unique_for_overwrite<std::uint8_t[]>(padded);
        if (!read(columns.get())) return {};
        std::fill_n(columns.get() + size, padded - size, 0);
        return std::shared_ptr<const VoxelModel>(new VoxelModel(std::move(columns), size));
    }

    std::span<const std::uint8_t> Bytes() const { return {storage.get(), size}; }

private:
    VoxelModel(std::unique_ptr<std::uint8_t[]> data, unsigned length)
        : storage(std::move(data)), size(length) {}

    const std::unique_ptr<const std::uint8_t[]> storage;
    const unsigned size;
};

using VoxelModelHandle = std::shared_ptr<const VoxelModel>;

}
