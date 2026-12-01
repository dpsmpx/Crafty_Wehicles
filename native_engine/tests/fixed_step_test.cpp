#include "fixed_step.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace std::chrono_literals;
using cv::core::FixedStep;
void check(bool pass, const char* message) {
    if (!pass) { std::cerr << message << '\n'; std::exit(1); }
}
int main() {
    for (auto hz : {60u, 120u}) for (auto fps : {30u, 60u, 90u, 120u, 144u}) {
        FixedStep clock(hz);
        for (std::uint64_t i = 0; i < fps * 60; ++i) {
            auto ns = ((i + 1) * 1'000'000'000 / fps) - (i * 1'000'000'000 / fps);
            auto steps = clock.advance(std::chrono::nanoseconds(ns));
            check(steps <= 8 && clock.alpha() >= 0 && clock.alpha() < 1, "bounds");
        }
        check(clock.ticks() == hz * 60 && clock.dropped_ticks() == 0 && clock.alpha() == 0, "cadence");
    }
    FixedStep clock;
    check(clock.advance(5ms) == 0 && clock.alpha() == 0.6, "partial");
    check(clock.advance(-1s) == 0 && clock.alpha() == 0.6, "negative");
    check(clock.advance(1s) == 8 && clock.dropped_ticks() == 112 && clock.alpha() == 0.6, "stall");
    clock.reset_phase();
    check(clock.alpha() == 0 && clock.ticks() == 8, "resume");
    check(clock.advance(25ms) == 3 && clock.ticks() == 11, "resume cadence");
    FixedStep fallback(0, 0);
    check(fallback.hz() == 120 && fallback.advance(1s) == 8, "invalid config");
    FixedStep extreme(1000, 1);
    check(extreme.advance(std::chrono::nanoseconds::max()) == 1 && extreme.alpha() < 1, "extreme interval");
    std::cout << "fixed_step checks passed\n";
}
