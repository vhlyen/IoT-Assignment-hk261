/*
 * BOARD B — ĐIỀU KHIỂN QUẠT DÙNG CHUNG CHO MỌI NGUỒN LỆNH
 *
 * Luồng: RPC/web/ESP-NOW -> Policy (quy tắc) -> driveOutput (GPIO).
 * Policy giữ Manual/Auto, ngưỡng và timeout. File này thêm mutex + GPIO.
 * Không viết GPIO trực tiếp trong callback RPC/web, tránh hai nơi ghi khác nhau.
 */
#include "fan_control.h"
#include "board_config.h"
#include "fan_output.h"
#include "event_log.h"
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <new>

namespace {
SemaphoreHandle_t policyMutex = nullptr;
fan_policy::Policy* policy = nullptr;
int previousFanOn = -1;

// Ngoài kiểm tra chân output, loại USB và vùng chân thường dùng flash/PSRAM.
// Vẫn phải đối chiếu revision thực tế; code không nhận biết dây đang cắm cổng nào.
bool usablePin(int pin) {
    return pin >= 0 && GPIO_IS_VALID_OUTPUT_GPIO(pin) &&
           pin != 19 && pin != 20 && !(pin >= 26 && pin <= 37);
}

// Chỉ gọi khi đang giữ policyMutex. Ghi GPIO khi ON/OFF thay đổi để giảm thao tác.
// Với module quạt: hạ cả hai chân trước, rồi mới đặt chiều cần bật.
void driveOutput() {
    const auto& state = policy->state();
    // Theo dõi cả mẫu và mode, kể cả lúc GPIO không đổi; tuyệt đối không ghi flash ở đây.
    event_log::observe(state, millis());
    if (!fanOutputConfigured || previousFanOn == static_cast<int>(state.fanOn))
        return;
    using namespace board_config;
    if (SinglePinOutput) {
        // Chế độ thử LED ngoài, không phải cấu hình dùng cho quạt hai chân.
        digitalWrite(FanS1, state.fanOn == SinglePinActiveHigh ? HIGH : LOW);
    } else {
        const auto levels = fan_output::dualInput(state.fanOn, FanReverse);
        digitalWrite(FanS1, LOW);
        digitalWrite(FanS2, LOW);
        digitalWrite(FanS1, levels.s1 ? HIGH : LOW);
        digitalWrite(FanS2, levels.s2 ? HIGH : LOW);
    }
    previousFanOn = state.fanOn;
    Serial.printf("[B][FAN] %s mode=%s reason=%s S1=%d S2=%d\n",
                  state.fanOn ? "ON" : "OFF", fan_policy::modeName(state.mode),
                  fan_policy::reasonName(state.reason), FanS1,
                  SinglePinOutput ? -1 : FanS2);
}
}  // namespace

bool fanOutputConfigured = false;

// Gọi một lần ngay trong setup. Đầu ra OFF trước khi chờ USB hoặc kết nối mạng.
bool beginFanControl() {
    using namespace board_config;
    fanOutputConfigured = usablePin(FanS1) &&
                          (SinglePinOutput || (usablePin(FanS2) && FanS1 != FanS2));
    if (fanOutputConfigured) {
        digitalWrite(FanS1, SinglePinOutput && !SinglePinActiveHigh ? HIGH : LOW);
        pinMode(FanS1, OUTPUT);
        if (!SinglePinOutput) {
            digitalWrite(FanS2, LOW);
            pinMode(FanS2, OUTPUT);
        }
    }
    policyMutex = xSemaphoreCreateMutex();
    policy = new (std::nothrow) fan_policy::Policy(SensorTimeoutMs, AutoOnCentiC,
                                                 AutoOffCentiC, fanOutputConfigured);
    return policyMutex != nullptr && policy != nullptr;
}

// Trả bản sao trạng thái; người gọi không giữ con trỏ vào dữ liệu dùng chung.
// tick trước khi đọc giúp web không hiển thị ON theo một mẫu đã hết hạn.
fan_policy::State fanState() {
    xSemaphoreTake(policyMutex, portMAX_DELAY);
    policy->tick(millis());
    driveOutput();
    const auto state = policy->state();
    xSemaphoreGive(policyMutex);
    return state;
}

// RPC và web đều gọi đây. Nếu Auto hoặc OTA, Policy trả lỗi và bỏ lệnh tay.
fan_policy::Error commandFan(bool on) {
    xSemaphoreTake(policyMutex, portMAX_DELAY);
    const auto result = policy->setFan(on, millis());
    driveOutput();
    xSemaphoreGive(policyMutex);
    return result;
}

// Chuyển Manual/Auto cũng dùng chung mutex. Về Manual -> OFF rồi đợi lệnh mới.
fan_policy::Error commandMode(fan_policy::Mode mode) {
    xSemaphoreTake(policyMutex, portMAX_DELAY);
    const auto result = policy->setMode(mode, millis());
    driveOutput();
    xSemaphoreGive(policyMutex);
    return result;
}

// Gói đã qua kiểm tra MAC/độ dài/version mới đến đây.
// receivedAt là millis của B lúc callback nhận, không lấy đồng hồ của A.
void acceptSensorPacket(const board_link::SensorPacket& packet, uint32_t receivedAt) {
    xSemaphoreTake(policyMutex, portMAX_DELAY);
    const bool accepted = policy->accept(packet, receivedAt, millis());
    driveOutput();
    xSemaphoreGive(policyMutex);
    if (accepted) {
        if ((packet.flags & board_link::TemperatureValid) != 0) {
            Serial.printf("[B][ESP-NOW] boot=%lu seq=%lu temperature=%.2f valid=1\n",
                          static_cast<unsigned long>(packet.bootId),
                          static_cast<unsigned long>(packet.sequence),
                          packet.temperatureCentiC / 100.0f);
        } else {
            // Không in sentinel INT32_MIN như một nhiệt độ âm rất lớn.
            Serial.printf("[B][ESP-NOW] boot=%lu seq=%lu temperature=N/A valid=0\n",
                          static_cast<unsigned long>(packet.bootId),
                          static_cast<unsigned long>(packet.sequence));
        }
    }
}

// OTA khóa mọi lệnh đổi quạt/mode; bộ điều khiển vẫn chạy để giữ OFF.
void beginFirmwareUpdate() {
    xSemaphoreTake(policyMutex, portMAX_DELAY);
    policy->beginUpdate();
    driveOutput();
    xSemaphoreGive(policyMutex);
}

// OTA tải/ghi thất bại: firmware cũ còn chạy, về Manual/OFF để người dùng thử lại.
void endFailedFirmwareUpdate() {
    xSemaphoreTake(policyMutex, portMAX_DELAY);
    policy->endFailedUpdate();
    driveOutput();
    xSemaphoreGive(policyMutex);
}

// Task độc lập với MQTT. Mất server không làm dừng kiểm tra timeout 15 giây.
void fan_control_task(void*) {
    for (;;) {
        fanState();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

// Chuyển snapshot sang JSON cho web hoặc telemetry.
// Cloud dùng sourceTemperature để không nhầm với temperature do Device A gửi.
void writeStateJson(JsonObject json, bool forCloud) {
    const auto state = fanState();
    const uint32_t age = millis() - state.receivedAtMs;
    const bool fresh = state.hasSample && age < board_config::SensorTimeoutMs;
    json["fanOn"] = state.fanOn;  // Trạng thái lệnh GPIO, không đo tốc độ cánh quạt.
    json["mode"] = fan_policy::modeName(state.mode);
    json["outputConfigured"] = state.outputConfigured;
    json["updating"] = state.updating;
    json["reason"] = fan_policy::reasonName(state.reason);
    json["sourceValid"] = fresh && state.sampleValid;
    if (fresh && state.sampleValid)
        json[forCloud ? "sourceTemperature" : "temperature"] = state.temperatureCentiC / 100.0f;
    else if (!forCloud)
        json["temperature"] = nullptr;
    json["sampleSeq"] = state.sequence;
    if (state.hasSample) json["sampleAgeMs"] = age;
    else if (!forCloud) json["sampleAgeMs"] = nullptr;
    json["sampleSource"] = state.hasSample ? (state.simulated ? "test" : "sensor") : "none";
    json["firmwareVersion"] = board_config::FirmwareVersion;
    json["n06HighTemperature"] = event_log::highTemperature();
}
