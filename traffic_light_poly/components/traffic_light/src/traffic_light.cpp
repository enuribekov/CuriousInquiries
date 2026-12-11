#include "traffic_light.hpp"
#include "esp_check.h"

namespace {

// Оголошення конкретних класів станів (приховані всередині модуля)
class GreenState final : public ITrafficState {
public:
    static const GreenState& instance() noexcept {
        static const GreenState inst;
        return inst;
    }
    void enter(TrafficLight& light) const override;
    void update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const override;
};

class GreenBlinkState final : public ITrafficState {
public:
    static const GreenBlinkState& instance() noexcept {
        static const GreenBlinkState inst;
        return inst;
    }
    void enter(TrafficLight& light) const override;
    void update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const override;
};

class YellowState final : public ITrafficState {
public:
    static const YellowState& instance() noexcept {
        static const YellowState inst;
        return inst;
    }
    void enter(TrafficLight& light) const override;
    void update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const override;
};

class RedState final : public ITrafficState {
public:
    static const RedState& instance() noexcept {
        static const RedState inst;
        return inst;
    }
    void enter(TrafficLight& light) const override;
    void update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const override;
};

class RedYellowState final : public ITrafficState {
public:
    static const RedYellowState& instance() noexcept {
        static const RedYellowState inst;
        return inst;
    }
    void enter(TrafficLight& light) const override;
    void update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const override;
};

class YellowBlinkState final : public ITrafficState {
public:
    static const YellowBlinkState& instance() noexcept {
        static const YellowBlinkState inst;
        return inst;
    }
    void enter(TrafficLight& light) const override;
    void update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const override;
};

// --- Реалізація переходів та поведінки кожного стану ---

void GreenState::enter(TrafficLight& light) const {
    light.setOutputs(false, false, true);
}
void GreenState::update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const {
    if (elapsed_ms >= Timings::GREEN_MS) {
        light.transitionTo(GreenBlinkState::instance(), current_ms);
    }
}

void GreenBlinkState::enter(TrafficLight& light) const {
    light.setOutputs(false, false, true);
}
void GreenBlinkState::update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const {
    light.handleBlinking(false, false, true, current_ms);
    if (elapsed_ms >= Timings::GREEN_BLINK_MS) {
        light.transitionTo(YellowState::instance(), current_ms);
    }
}

void YellowState::enter(TrafficLight& light) const {
    light.setOutputs(false, true, false);
}
void YellowState::update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const {
    if (elapsed_ms >= Timings::YELLOW_MS) {
        light.transitionTo(RedState::instance(), current_ms);
    }
}

void RedState::enter(TrafficLight& light) const {
    light.setOutputs(true, false, false);
}
void RedState::update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const {
    if (elapsed_ms >= Timings::RED_MS) {
        light.transitionTo(RedYellowState::instance(), current_ms);
    }
}

void RedYellowState::enter(TrafficLight& light) const {
    light.setOutputs(true, true, false);
}
void RedYellowState::update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const {
    if (elapsed_ms >= Timings::RED_YELLOW_MS) {
        light.transitionTo(GreenState::instance(), current_ms);
    }
}

void YellowBlinkState::enter(TrafficLight& light) const {
    light.setOutputs(false, true, false);
}
void YellowBlinkState::update(TrafficLight& light, uint32_t current_ms, uint32_t elapsed_ms) const {
    (void)elapsed_ms;
    light.handleBlinking(false, true, false, current_ms);
}

} // namespace

// --- Реалізація контексту TrafficLight ---

TrafficLight::TrafficLight(const HardwarePins& pins) noexcept
    : pins_(pins) {}

void TrafficLight::init(uint32_t current_ms) {
    initHardware();
    transitionTo(GreenState::instance(), current_ms);
}

void TrafficLight::update(uint32_t current_ms) {
    pollButton(current_ms);
    if (current_state_ != nullptr) {
        const uint32_t elapsed_ms = current_ms - state_entered_ms_;
        current_state_->update(*this, current_ms, elapsed_ms);
    }
}

void TrafficLight::transitionTo(const ITrafficState& next_state, uint32_t current_ms) {
    current_state_ = &next_state;
    state_entered_ms_ = current_ms;
    last_blink_ms_ = current_ms;
    blink_output_ = true;
    current_state_->enter(*this);
}

void TrafficLight::handleBlinking(bool red, bool yellow, bool green, uint32_t current_ms) {
    if ((current_ms - last_blink_ms_) >= Timings::BLINK_PERIOD_MS) {
        last_blink_ms_ = current_ms;
        blink_output_ = !blink_output_;
        setOutputs(
            red && blink_output_,
            yellow && blink_output_,
            green && blink_output_
        );
    }
}

void TrafficLight::setOutputs(bool red, bool yellow, bool green) const {
    if (led_strip_ == nullptr) {
        return;
    }

    constexpr uint8_t BRIGHTNESS = 25;
    const uint8_t r = (red || yellow) ? BRIGHTNESS : 0U;
    const uint8_t g = (green || yellow) ? BRIGHTNESS : 0U;
    const uint8_t b = 0U;

    ESP_ERROR_CHECK(led_strip_set_pixel(led_strip_, 0, r, g, b));
    ESP_ERROR_CHECK(led_strip_refresh(led_strip_));
}

void TrafficLight::initHardware() {
    led_strip_config_t strip_config = {};
    strip_config.strip_gpio_num = pins_.rgb_led;
    strip_config.max_leds = 1;
    strip_config.led_pixel_format = LED_PIXEL_FORMAT_GRB;
    strip_config.led_model = LED_MODEL_WS2812;

    led_strip_rmt_config_t rmt_config = {};
    rmt_config.clk_src = RMT_CLK_SRC_DEFAULT;
    rmt_config.resolution_hz = 10 * 1000 * 1000;

    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip_));
    ESP_ERROR_CHECK(led_strip_clear(led_strip_));

    gpio_config_t btn_conf = {};
    btn_conf.pin_bit_mask = (1ULL << pins_.button);
    btn_conf.mode = GPIO_MODE_INPUT;
    btn_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    btn_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    btn_conf.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&btn_conf));
}

void TrafficLight::toggleYellowBlinkMode(uint32_t current_ms) {
    yellow_blink_mode_ = !yellow_blink_mode_;
    if (yellow_blink_mode_) {
        transitionTo(YellowBlinkState::instance(), current_ms);
    } else {
        transitionTo(RedState::instance(), current_ms);
    }
}

void TrafficLight::pollButton(uint32_t current_ms) {
    const bool raw = (gpio_get_level(pins_.button) != 0);

    if (raw != last_raw_button_) {
        last_raw_button_ = raw;
        last_debounce_ms_ = current_ms;
    } else if ((current_ms - last_debounce_ms_) >= Timings::DEBOUNCE_MS &&
               raw != stable_button_) {
        stable_button_ = raw;
        if (!stable_button_) {
            toggleYellowBlinkMode(current_ms);
        }
    }
}
