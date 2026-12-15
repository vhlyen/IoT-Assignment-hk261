/*
 * T06 — GỬI NHIỆT ĐỘ TỪ A SANG B
 * Mỗi gói chứa bootId/seq, số đo nhân 100 và cờ valid/test. Dùng cùng header với B.
 * Mỗi lần chỉ có một gói đang chờ kết quả để callback không bị ghép nhầm gói.
 * MAC_ACK xác nhận tầng MAC; không chứng minh quạt B đã thực sự xử lý.
 */
#include "espnow_sender.h"
#include "board_config.h"
#include "espnow_protocol.h"

#include <esp_now.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <freertos/queue.h>
#include <WiFi.h>
#include <cmath>
#include <cstring>

namespace {
QueueHandle_t sendResults = nullptr;
board_link::SensorPacket pendingPacket{};
bool ready = false;
bool pending = false;
bool inFlight = false;
uint8_t attempts = 0;
uint32_t retryAt = 0;
uint32_t bootId = 0;

// Callback task Wi-Fi chỉ đẩy kết quả vào queue; không Serial, delay hoặc gọi MQTT tại đây.
void onSent(const uint8_t*, esp_now_send_status_t result) {
    // Callback Wi-Fi: chỉ đẩy kết quả vào queue.
    xQueueSend(sendResults, &result, 0);
}

// Hết số lần thử thì bỏ gói hiện tại, không chặn lượt đo tiếp theo.
void reportFailure() {
    Serial.printf("[A][ESP-NOW] seq=%lu that bai sau %u lan; kiem tra MAC/kenh/B.\n",
                  static_cast<unsigned long>(pendingPacket.sequence), attempts);
    pending = false;
}
}  // namespace

// MAC B phải là Station MAC unicast và không được toàn 0. Khởi tạo queue/callback/peer.
// peer.channel=0 đi theo channel Station hiện tại; A/B vẫn phải cùng channel thực.
void beginEspNowSender() {
    if (!board_config::EspNowEnabled) {
        Serial.println("[A][ESP-NOW] Chua bat. Dien MAC B va bat EspNowEnabled khi ghep T06.");
        return;
    }
    const auto& mac = board_config::BoardBMac;
    const bool zeroMac = (mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]) == 0;
    if (zeroMac || (mac[0] & 1) != 0) {
        Serial.println("[A][ESP-NOW] Can MAC unicast Station cua Board B.");
        return;
    }
    sendResults = xQueueCreate(4, sizeof(esp_now_send_status_t));
    if (sendResults == nullptr) {
        Serial.println("[A][ESP-NOW] Tao queue that bai.");
        return;
    }
    if (esp_now_init() != ESP_OK) {
        vQueueDelete(sendResults);
        sendResults = nullptr;
        Serial.println("[A][ESP-NOW] Khoi tao that bai.");
        return;
    }
    esp_now_peer_info_t peer{};
    std::memcpy(peer.peer_addr, mac, 6);
    peer.channel = 0;  // Theo channel hiện tại của Wi-Fi Station.
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    if (esp_now_register_send_cb(onSent) != ESP_OK || esp_now_add_peer(&peer) != ESP_OK) {
        esp_now_deinit();
        vQueueDelete(sendResults);
        sendResults = nullptr;
        Serial.println("[A][ESP-NOW] Dang ky callback/peer that bai.");
        return;
    }
    bootId = esp_random();
    ready = true;
    Serial.printf("[A][ESP-NOW] Peer B=%02X:%02X:%02X:%02X:%02X:%02X\n",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

// Tạo packet từ snapshot. Lỗi cảm biến có gói riêng với cờ TemperatureValid tắt.
// Mẫu test có cờ Simulated để B/web phân biệt với số đo thật.
bool offerEspNowSample(const SensorSample& sample) {
    if (!ready) {
        return true;  // Tắt/chưa cấu hình: không lặp xử lý cùng một mẫu.
    }
    if (pending) {
        return false;
    }
    pendingPacket = {};
    pendingPacket.magic = board_link::Magic;
    pendingPacket.version = board_link::Version;
    pendingPacket.bootId = bootId;
    pendingPacket.sequence = sample.sequence;
    pendingPacket.capturedAtMs = sample.capturedAtMs;
    pendingPacket.temperatureCentiC = board_link::MissingValue;
    pendingPacket.humidityCentiPercent = board_link::MissingValue;
    if (sample.valid) {
        pendingPacket.flags |= board_link::TemperatureValid;
        pendingPacket.temperatureCentiC = lroundf(sample.temperature * 100);
    }
    if (sample.humidityValid) {
        pendingPacket.flags |= board_link::HumidityValid;
        pendingPacket.humidityCentiPercent = lroundf(sample.humidity * 100);
    }
    if (sample.source == SampleSource::Test) {
        pendingPacket.flags |= board_link::Simulated;
    }
    attempts = 0;
    pending = true;
    retryAt = millis();
    return true;
}

// Xử lý ACK trong task gửi, thử lại sau 250 ms nếu lỗi, tối đa ba lần.
// Không gửi gói đã quá hạn. Không gửi gói tiếp theo khi gói trước còn inFlight.
void updateEspNowSender() {
    if (!ready) {
        return;
    }
    esp_now_send_status_t result;
    while (xQueueReceive(sendResults, &result, 0) == pdTRUE) {
        inFlight = false;
        if (result == ESP_NOW_SEND_SUCCESS) {
            Serial.printf("[A][ESP-NOW] seq=%lu MAC_ACK, valid=%d\n",
                          static_cast<unsigned long>(pendingPacket.sequence),
                          (pendingPacket.flags & board_link::TemperatureValid) != 0);
            pending = false;
        } else if (attempts >= board_config::EspNowMaxAttempts) {
            reportFailure();
        } else {
            retryAt = millis() + board_config::EspNowRetryMs;
        }
    }
    if (!pending || inFlight || static_cast<int32_t>(millis() - retryAt) < 0) {
        return;
    }
    if (static_cast<uint32_t>(millis() - pendingPacket.capturedAtMs) >
        board_config::MaxSampleAgeMs) {
        Serial.println("[A][ESP-NOW] Bo mau da cu.");
        pending = false;
        return;
    }
    ++attempts;
    const esp_err_t status = esp_now_send(board_config::BoardBMac,
                                        reinterpret_cast<const uint8_t*>(&pendingPacket),
                                        sizeof(pendingPacket));
    if (status == ESP_OK) {
        inFlight = true;
    } else if (attempts >= board_config::EspNowMaxAttempts) {
        reportFailure();
    } else {
        retryAt = millis() + board_config::EspNowRetryMs;
    }
}

// Task riêng khoảng 20 ms/lượt. MQTT chờ server không làm dừng đường A->B.
// Chỉ nhận mẫu có seq mới; seq được giữ nguyên giữa các lần retry.
void espnow_sender(void*) {
    beginEspNowSender();
    uint32_t sentSequence = 0;
    for (;;) {
        updateEspNowSender();
        const SensorSample sample = latestSample();
        if (sampleIsFresh(sample, millis()) && sample.sequence != sentSequence &&
            offerEspNowSample(sample)) {
            sentSequence = sample.sequence;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
