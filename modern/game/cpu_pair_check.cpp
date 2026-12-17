// SPDX-License-Identifier: GPL-3.0-or-later
#include "cpu_pair.h"
#include <chrono>
#include <cstdio>
#include <semaphore>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed line %d: %s\n", __LINE__, #x); return 1; } } while(false)

int main()
{
    using YR::Cpu::Pair;
    using Result = Pair::Result;
    using namespace std::chrono_literals;
    constexpr auto flag = L"YR_X64_SERIAL_AUTOSAVE";
    constexpr auto other = L"YR_X64_SERIAL_PREFLIGHT";
    CHECK(SetEnvironmentVariableW(other, L"0"));
    CHECK(SetEnvironmentVariableW(flag, L"1"));
    CHECK(!YR::Cpu::AllowWorker(flag));
    CHECK(YR::Cpu::AllowWorker(other) == Pair::Available());
    CHECK(SetEnvironmentVariableW(flag, L"10"));
    CHECK(YR::Cpu::AllowWorker(flag) == Pair::Available());
    CHECK(SetEnvironmentVariableW(flag, nullptr));
    CHECK(YR::Cpu::AllowWorker(flag) == Pair::Available());

    Pair serial(false);
    int steps = 0;
    CHECK(!serial.Enabled());
    CHECK(serial.Run([&]() noexcept { steps = 1; }, [&]() noexcept { steps *= 2; }) == Result::Serial);
    CHECK(steps == 2);

    Pair pair;
    CHECK(pair.Enabled() == Pair::Available());
    auto expected = pair.Enabled() ? Result::Parallel : Result::Serial;
    std::printf("worker=%d\n", pair.Enabled());
    const auto owner = std::this_thread::get_id();
    for (int i = 0; i < 10000; ++i) {
        int a = 0, b = 0;
        std::thread::id other;
        CHECK(pair.Run([&]() noexcept { a = i + 7; },
                       [&]() noexcept { b = i + 11; other = std::this_thread::get_id(); }) == expected);
        CHECK(a == i + 7 && b == i + 11 && (other != owner) == pair.Enabled());
    }

    // Both nested sends encounter an occupied slot. Neither may overwrite it.
    auto nested = [&](int& output) noexcept {
        auto status = pair.Run([&]() noexcept { output = 2; }, [&]() noexcept { output *= 3; });
        if (status != Result::Serial) output = -1;
    };
    int a = 0, b = 0;
    CHECK(pair.Run([&]() noexcept { nested(a); }, [&]() noexcept { nested(b); }) == expected);
    CHECK(a == 6 && b == 6);

    std::stop_source stopped;
    stopped.request_stop();
    CHECK(pair.Run([&]() noexcept { ++a; }, [&]() noexcept { ++b; }, stopped.get_token()) == Result::Cancelled);
    CHECK(a == 6 && b == 6);
    if (pair.Enabled()) {
        for (bool frontFirst : {false, true}) {
            std::binary_semaphore done(0);
            int value = 0, seen = 0;
            auto half = [&](bool front) noexcept {
                if (front == frontFirst) {
                    value = front ? 7 : 11;
                    done.release();
                } else if (done.try_acquire_for(5s)) {
                    seen = value;
                }
            };
            CHECK(pair.Run([&]() noexcept { half(true); }, [&]() noexcept { half(false); }) == Result::Parallel);
            CHECK(seen == (frontFirst ? 7 : 11));
        }
        std::stop_source stop;
        std::binary_semaphore entered(0), resume(0);
        int returned = 0;
        CHECK(pair.Run([&]() noexcept {
            if (entered.try_acquire_for(5s)) stop.request_stop();
            resume.release();
        }, [&]() noexcept {
            entered.release();
            if (resume.try_acquire_for(5s)) returned = 1;
        }, stop.get_token()) == Result::Cancelled);
        CHECK(returned == 1);
        CHECK(pair.Run([]() noexcept {}, [&]() noexcept { returned = 2; }) == Result::Parallel);
        CHECK(returned == 2);
    }
    for (int i = 0; i < 32; ++i) {
        Pair fresh;
        if (i % 2) {
            int value = 0;
            fresh.Run([]() noexcept {}, [&]() noexcept { ++value; });
            CHECK(value == 1);
        }
    }
    return 0;
}
