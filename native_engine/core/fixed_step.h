#pragma once
#include <chrono>
#include <cstdint>

namespace cv::core {
// Adapted from Galdhold core::FixedStep: fixed simulation cadence,
// bounded catch-up and interpolation independent of render FPS.
// Integer scaled nanoseconds prevent fractional tick drift at 120 Hz.
class FixedStep {
public:
    static constexpr std::uint32_t default_hz = 120;
    static constexpr std::uint32_t default_max_steps = 8;
    explicit constexpr FixedStep(std::uint32_t hz = default_hz,
                                 std::uint32_t max_steps = default_max_steps)
        : hz_(hz >= 1 && hz <= 1000 ? hz : default_hz),
          max_steps_(max_steps >= 1 && max_steps <= 1000 ? max_steps : default_max_steps) {}
    [[nodiscard]] std::uint32_t advance(std::chrono::nanoseconds elapsed) noexcept {
        if (elapsed.count() <= 0) return 0;
        const auto ns = static_cast<std::uint64_t>(elapsed.count());
        const auto scaled = (ns % billion) * hz_ + phase_;
        const auto due = (ns / billion) * hz_ + scaled / billion;
        phase_ = scaled % billion;
        const auto run = due > max_steps_ ? max_steps_ : static_cast<std::uint32_t>(due);
        ticks_ += run;
        dropped_ += due - run;
        return run;
    }
    [[nodiscard]] constexpr std::uint32_t hz() const noexcept { return hz_; }
    [[nodiscard]] constexpr double step_seconds() const noexcept { return 1.0 / hz_; }
    [[nodiscard]] constexpr double alpha() const noexcept { return static_cast<double>(phase_) / billion; }
    [[nodiscard]] constexpr std::uint64_t ticks() const noexcept { return ticks_; }
    [[nodiscard]] constexpr std::uint64_t dropped_ticks() const noexcept { return dropped_; }
    // On pause/resume, discard fractional time; caller resets wall clock anchor.
    constexpr void reset_phase() noexcept { phase_ = 0; }
private:
    static constexpr std::uint64_t billion = 1'000'000'000;
    std::uint32_t hz_, max_steps_;
    std::uint64_t phase_ = 0, ticks_ = 0, dropped_ = 0;
};
} // namespace cv::core
