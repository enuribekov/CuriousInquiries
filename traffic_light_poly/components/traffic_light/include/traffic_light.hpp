#pragma once

#include "driver/gpio.h"
#include "led_strip.h"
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

class TrafficLight; // Попереднє оголошення контексту

// Абстрактний базовий клас (інтерфейс) стану
class ITrafficState {
public:
    virtual ~ITrafficState() = default;
    virtual void enter(TrafficLight& light) const = 0;
    virtual void update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const = 0;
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

    void init(uint32_t current_ms);
    void update(uint32_t current_ms);

    // Методи, доступні для об'єктів станів (Context API)
    void transitionTo(const ITrafficState& next_state, uint32_t current_ms);
    void setOutputs(bool red, bool yellow, bool green) const;
    void handleBlinking(bool red, bool yellow, bool green, uint32_t current_ms);

private:
    const HardwarePins pins_;
    led_strip_handle_t led_strip_ = nullptr;

    const ITrafficState* current_state_ = nullptr;
    bool yellow_blink_mode_ = false;
    bool blink_output_ = false;
    uint32_t state_entered_ms_ = 0;
    uint32_t last_blink_ms_ = 0;

    bool last_raw_button_ = true;
    bool stable_button_ = true;
    uint32_t last_debounce_ms_ = 0;

    void initHardware();
    void toggleYellowBlinkMode(uint32_t current_ms);
    void pollButton(uint32_t current_ms);
};
