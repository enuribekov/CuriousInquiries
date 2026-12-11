#include "traffic_light.hpp"
#include "esp_check.h"

TrafficLight::TrafficLight(const HardwarePins& pins) noexcept
    : pins_(pins) {}

const TrafficLight::StateConfig& TrafficLight::getConfig(TrafficState st) noexcept {
    return STATE_TABLE[static_cast<size_t>(st)];
}

void TrafficLight::init(uint32_t current_ms, TrafficState initial_state) {
    initHardware();
    enterState(initial_state, current_ms);
}

void TrafficLight::update(uint32_t current_ms) {
    pollButton(current_ms);
    updateState(current_ms);
}

void TrafficLight::initHardware() {
    led_strip_config_t strip_config = {};
    strip_config.strip_gpio_num = pins_.rgb_led;
    strip_config.max_leds = 1;
    strip_config.led_model = LED_MODEL_WS2812;
    strip_config.led_pixel_format = LED_PIXEL_FORMAT_GRB;

    led_strip_rmt_config_t rmt_config = {};
    rmt_config.clk_src = RMT_CLK_SRC_DEFAULT;
    rmt_config.resolution_hz = 10 * 1000 * 1000; // 10 МГц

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

void TrafficLight::applyOutputs(bool red, bool yellow, bool green) const {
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

void TrafficLight::enterState(TrafficState next_state, uint32_t current_ms) {
    state_ = next_state;
    state_entered_ms_ = current_ms;
    last_blink_ms_ = current_ms;
    blink_output_ = true;

    const StateConfig& cfg = getConfig(state_);
    applyOutputs(cfg.red, cfg.yellow, cfg.green);
}

void TrafficLight::toggleYellowBlinkMode(uint32_t current_ms) {
    yellow_blink_mode_ = !yellow_blink_mode_;
    if (yellow_blink_mode_) {
        enterState(TrafficState::YELLOW_BLINK, current_ms);
    } else {
        enterState(TrafficState::RED, current_ms);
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

void TrafficLight::updateState(uint32_t current_ms) {
    const StateConfig& cfg = getConfig(state_);
    const uint32_t elapsed = current_ms - state_entered_ms_;

    if (cfg.is_blinking && (current_ms - last_blink_ms_) >= Timings::BLINK_PERIOD_MS) {
        last_blink_ms_ = current_ms;
        blink_output_ = !blink_output_;
        applyOutputs(
            cfg.red && blink_output_,
            cfg.yellow && blink_output_,
            cfg.green && blink_output_
        );
    }

    if (cfg.duration_ms > 0U && elapsed >= cfg.duration_ms) {
        enterState(cfg.next_state, current_ms);
    }
}
