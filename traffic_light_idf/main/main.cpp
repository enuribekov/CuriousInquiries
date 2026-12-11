#include "traffic_light.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdint>

namespace {

inline uint32_t nowMs() {
    return static_cast<uint32_t>(pdTICKS_TO_MS(xTaskGetTickCount()));
}

void trafficLightTask(void* arg) {
    auto* light = static_cast<TrafficLight*>(arg);
    light->init(nowMs(), TrafficState::GREEN);

    while (true) {
        light->update(nowMs());
        vTaskDelay(pdMS_TO_TICKS(Timings::TASK_POLL_MS));
    }
}

TrafficLight main_light({
    .rgb_led = GPIO_NUM_48,
    .button = GPIO_NUM_0
});

} // namespace

extern "C" void app_main() {
    constexpr uint32_t TASK_STACK_SIZE = 3072;
    constexpr UBaseType_t TASK_PRIORITY = 5;

    xTaskCreate(
        trafficLightTask,
        "traffic_light_task",
        TASK_STACK_SIZE,
        &main_light,
        TASK_PRIORITY,
        nullptr
    );
}
