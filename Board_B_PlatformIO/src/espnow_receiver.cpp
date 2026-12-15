/*
 * NHẬN ESP-NOW TRÊN B
 * Callback chạy trong ngữ cảnh task Wi-Fi của SDK: chỉ lọc nhanh và chép vào queue.
 * Task nhận riêng mới giải mã gói, kiểm tra seq và điều khiển quạt.
 */
#include "espnow_receiver.h"
#include "board_config.h"
#include "espnow_protocol.h"
#include "fan_control.h"
#include <esp_now.h>
#include <freertos/queue.h>
#include <atomic>
#include <cstring>

namespace {
struct Received {
    uint8_t bytes[sizeof(board_link::SensorPacket)];
    uint32_t receivedAtMs;
};
QueueHandle_t incoming = nullptr;
std::atomic<bool> ready{false};
// Kiểm tra đúng MAC A và đúng 24 byte. receivedAtMs lấy tại lúc nhận, không phải lúc queue được xử lý.
// Queue đầy thì bỏ gói; gói mới sau 5 giây có thể phục hồi. Không kéo dài tuổi của mẫu cũ.
void onReceived(const uint8_t* mac, const uint8_t* data, int length) {
    if (mac == nullptr || data == nullptr ||
        length != sizeof(board_link::SensorPacket) ||
        std::memcmp(mac, board_config::BoardAMac, 6) != 0) return;
    Received message{};
    std::memcpy(message.bytes, data, sizeof(message.bytes));
    message.receivedAtMs = millis();
    xQueueSend(incoming, &message, 0);
}
}  // namespace

// Khởi tạo sau WiFi.mode(WIFI_STA). MAC toàn 0 hoặc multicast bị từ chối.
// B không cần add peer để nhận unicast không mã hóa; A phải khai báo B là peer gửi.
bool beginEspNowReceiver() {
    if (!board_config::EspNowEnabled) return false;
    const auto& mac = board_config::BoardAMac;
    if ((mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]) == 0 ||
        (mac[0] & 1) != 0) {
        Serial.println("[B][ESP-NOW] Dien Station MAC cua A trong board_config.h.");
        return false;
    }
    incoming = xQueueCreate(12, sizeof(Received));
    if (incoming == nullptr || esp_now_init() != ESP_OK) {
        if (incoming != nullptr) vQueueDelete(incoming);
        incoming = nullptr;
        Serial.println("[B][ESP-NOW] Khoi tao that bai.");
        return false;
    }
    if (esp_now_register_recv_cb(onReceived) != ESP_OK) {
        esp_now_deinit();
        vQueueDelete(incoming);
        incoming = nullptr;
        return false;
    }
    ready.store(true);
    Serial.println("[B][ESP-NOW] San sang nhan A; cung header 24 byte va cung channel.");
    return true;
}
// Cờ atomic để web/telemetry biết receiver đã khởi tạo và được cấu hình MAC.
bool espNowReady() { return ready.load(); }
// Lấy từng gói khỏi queue rồi kiểm tra magic/version/cờ/giá trị bằng header chung.
// Chỉ gói hợp lệ mới được chuyển cho bộ điều khiển; packet lỗi không thành 0°C.
void espnow_receiver_task(void*) {
    for (;;) {
        Received message{};
        if (ready.load() &&
            xQueueReceive(incoming, &message, pdMS_TO_TICKS(20)) == pdTRUE) {
            board_link::SensorPacket packet{};
            if (board_link::decode(message.bytes, sizeof(message.bytes), packet))
                acceptSensorPacket(packet, message.receivedAtMs);
            else
                Serial.println("[B][ESP-NOW] Bo goi sai dinh dang.");
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
}
