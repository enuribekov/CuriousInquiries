#pragma once

#include "driver/gpio.h"
#include "led_strip.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace Timings {
constexpr uint32_t GREEN_MS = 5000;
constexpr uint32_t GREEN_BLINK_MS = 3000;
constexpr uint32_t YELLOW_MS = 2000;
constexpr uint32_t RED_MS = 5000;
constexpr uint32_t RED_YELLOW_MS = 1500;
constexpr uint32_t BLINK_PERIOD_MS = 500;
constexpr uint32_t DEBOUNCE_MS = 40;
constexpr uint32_t TASK_POLL_MS = 10;
} // namespace Timings

enum class TrafficState : uint8_t {
    GREEN = 0,
    GREEN_BLINK,
    YELLOW,
    RED,
    RED_YELLOW,
    YELLOW_BLINK,
    COUNT
};

class TrafficLight {
public:
    struct HardwarePins {
        gpio_num_t rgb_led;
        gpio_num_t button;
    };

    explicit TrafficLight(const HardwarePins& pins) noexcept;

    TrafficLight(const TrafficLight&) = delete;
    TrafficLight& operator=(const TrafficLight&) = delete;

    void init(uint32_t current_ms, TrafficState initial_state = TrafficState::GREEN);
    void update(uint32_t current_ms);

private:
    struct StateConfig {
        bool red;
        bool yellow;
        bool green;
        bool is_blinking;
        uint32_t duration_ms;
        TrafficState next_state;
    };

    static constexpr std::array<StateConfig, static_cast<size_t>(TrafficState::COUNT)> STATE_TABLE = {{
        { false, false, true,  false, Timings::GREEN_MS,       TrafficState::GREEN_BLINK },
        { false, false, true,  true,  Timings::GREEN_BLINK_MS, TrafficState::YELLOW },
        { false, true,  false, false, Timings::YELLOW_MS,      TrafficState::RED },
        { true,  false, false, false, Timings::RED_MS,         TrafficState::RED_YELLOW },
        { true,  true,  false, false, Timings::RED_YELLOW_MS,  TrafficState::GREEN },
        { false, true,  false, true,  0,                       TrafficState::YELLOW_BLINK }
    }};

    const HardwarePins pins_;
    led_strip_handle_t led_strip_ = nullptr;

    TrafficState state_ = TrafficState::GREEN;
    bool yellow_blink_mode_ = false;
    bool blink_output_ = false;
    uint32_t state_entered_ms_ = 0;
    uint32_t last_blink_ms_ = 0;

    bool last_raw_button_ = true;
    bool stable_button_ = true;
    uint32_t last_debounce_ms_ = 0;

    static const StateConfig& getConfig(TrafficState st) noexcept;

    void initHardware();
    void applyOutputs(bool red, bool yellow, bool green) const;
    void enterState(TrafficState next_state, uint32_t current_ms);
    void toggleYellowBlinkMode(uint32_t current_ms);
    void pollButton(uint32_t current_ms);
    void updateState(uint32_t current_ms);
};
