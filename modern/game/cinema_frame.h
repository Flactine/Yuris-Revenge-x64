// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ecs/world_lifetime.h"
#include "extensions/cinema.h"
#include <memory>
#include <string>

namespace YR::Display {
// A text action may replace the service's strings before the HUD is drawn.
// Only a text change owns a new copy. A nested render can replace the cache
// without changing the immutable strings still held by the outer render.
class CinemaTextSource {
    struct Text {
        std::wstring title, location, subtitle;
        explicit Text(const YR_CinemaFrameV1& f) :
            title(f.title ? f.title : L""), location(f.location ? f.location : L""),
            subtitle(f.subtitle ? f.subtitle : L"") {}
    };
    struct Key {
        std::uint64_t world{}, service{}, revision{};
        bool title{}, location{}, subtitle{};
        bool operator==(const Key&) const = default;
    };
    Key key;
    std::shared_ptr<const Text> text;
    std::uint64_t serial{};

public:
    struct Frame {
        YR_CinemaFrameV1 value{};
        std::shared_ptr<const Text> storage;
        std::uint64_t world{}, service{}, content{};

        bool Current(std::uint64_t epoch) const noexcept
        {
            return service == epoch && world == ECS::WorldLifetime();
        }
    };

    Frame Capture(const YR_CinemaFrameV1& frame, std::uint64_t service)
    {
        const Key next{ECS::WorldLifetime(), service, frame.revision,
            frame.title != nullptr, frame.location != nullptr, frame.subtitle != nullptr};
        if (next != key) {
            if (next.title || next.location || next.subtitle) {
                try {
                    text = std::make_shared<Text>(frame);
                } catch (const std::bad_alloc&) {
                    // A failed allocation must not borrow the input or reuse a
                    // previous subtitle. Retry on the next call with this key.
                    auto bars = frame;
                    bars.title = bars.location = bars.subtitle = nullptr;
                    return {bars, {}, next.world, service, 0};
                }
            } else text.reset();
            key = next;
            ++serial;
        }
        Frame out{frame, text, next.world, service, serial};
        if (next.title) out.value.title = text->title.c_str();
        if (next.location) out.value.location = text->location.c_str();
        if (next.subtitle) out.value.subtitle = text->subtitle.c_str();
        return out;
    }
};
} // namespace YR::Display
