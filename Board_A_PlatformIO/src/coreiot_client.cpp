/*
 * KẾT NỐI COREIOT CỦA A
 * Token dùng ở trường username MQTT, không phải mật khẩu tài khoản dashboard.
 * Chỉ task này dùng PubSubClient; task đo và task ESP-NOW không bị chặn theo socket.
 */
#include "coreiot_client.h"
#include "board_config.h"
#include "espnow_sender.h"
#include "global.h"

#include <WiFi.h>
#include <PubSubClient.h>
#include <esp_wifi.h>
#include <cstdio>
#include <cstring>

namespace {
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
uint32_t lastMqttAttempt = 0;
uint32_t lastWifiAttempt = 0;
bool previouslyConnected = false;

// Thử lại theo lịch khi Wi-Fi/server chưa sẵn sàng. Không chờ trong vòng while vô hạn.
// Client ID gắn MAC để hai board không dùng cùng ID rồi ngắt phiên của nhau.
void connectMqttIfNeeded(bool cloudConfigured) {
    if (WiFi.status() != WL_CONNECTED) {
        if (mqtt.connected()) {
            mqtt.disconnect();
        }
        if (static_cast<uint32_t>(millis() - lastWifiAttempt) >=
            board_config::WifiRetryMs) {
            lastWifiAttempt = millis();
            Serial.println("[A][WIFI] Dang cho Wi-Fi, thu ket noi lai.");
            WiFi.reconnect();
        }
        previouslyConnected = false;
        return;
    }
    if (!previouslyConnected) {
        Serial.printf("[A][WIFI] IP=%s channel=%d MAC=%s\n",
                      WiFi.localIP().toString().c_str(), WiFi.channel(),
                      WiFi.macAddress().c_str());
        previouslyConnected = true;
    }
    if (!cloudConfigured || mqtt.connected() ||
        static_cast<uint32_t>(millis() - lastMqttAttempt) < board_config::MqttRetryMs) {
        return;
    }
    lastMqttAttempt = millis();
    char clientId[32];
    snprintf(clientId, sizeof(clientId), "BoardA-%012llX",
             static_cast<unsigned long long>(ESP.getEfuseMac()));
    if (mqtt.connect(clientId, COREIOT_TOKEN, nullptr)) {
        Serial.println("[A][MQTT] Da ket noi CoreIOT.");
    } else {
        Serial.printf("[A][MQTT] Loi state=%d (4/5: token, -2: mang/server).\n", mqtt.state());
    }
}

// Tạo JSON có giới hạn. Mẫu lỗi vẫn gửi sensorValid=false nhưng bỏ temperature/humidity,
// tránh biến lỗi đọc thành nhiệt độ 0°C. Server có thể còn giữ temperature cũ.
bool publishSample(const SensorSample& sample) {
    char fields[110] = "";
    char humidityField[40] = "";
    const bool valid = sample.valid && sampleIsFresh(sample, millis());
    if (valid) {
        snprintf(fields, sizeof(fields), ",\"temperature\":%.2f", sample.temperature);
        if (sample.humidityValid) {
            snprintf(humidityField, sizeof(humidityField), ",\"humidity\":%.2f", sample.humidity);
        }
    }
    char payload[320];
    const int length = snprintf(
        payload, sizeof(payload),
        "{\"sensorValid\":%s,\"humidityValid\":%s,\"sampleSource\":\"%s\","
        "\"sampleSeq\":%lu,\"sampleAgeMs\":%lu,\"firmwareVersion\":\"%s\"%s%s}",
        valid ? "true" : "false", valid && sample.humidityValid ? "true" : "false",
        sourceName(sample.source), static_cast<unsigned long>(sample.sequence),
        static_cast<unsigned long>(millis() - sample.capturedAtMs),
        board_config::FirmwareVersion, fields, humidityField);
    if (length < 0 || static_cast<size_t>(length) >= sizeof(payload)) {
        Serial.println("[A][MQTT] Payload qua dai.");
        return false;
    }
    if (!mqtt.publish("v1/devices/me/telemetry", payload)) {
        Serial.println("[A][MQTT] Publish that bai, se thu lai.");
        return false;
    }
    Serial.printf("[A][MQTT] Published %s\n", payload);
    return true;
}
}  // namespace

// Khởi tạo Wi-Fi Station, tạo task ESP-NOW riêng, duy trì MQTT và gửi snapshot mới.
// Lần nối lại chỉ gửi mẫu mới nhất còn hạn, không phát lại toàn bộ lịch sử mất mạng.
void mqtt_telemetry(void*) {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    Serial.printf("[A] Station MAC=%s\n", WiFi.macAddress().c_str());
    if (WiFi.status() != WL_CONNECTED) {
        esp_wifi_set_channel(board_config::OfflineWifiChannel, WIFI_SECOND_CHAN_NONE);
    }
    const bool wifiConfigured = WIFI_NAME[0] != '\0' &&
                                strcmp(WIFI_NAME, "YOUR_WIFI_SSID") != 0;
    const bool cloudConfigured = COREIOT_TOKEN[0] != '\0' &&
                                 strcmp(COREIOT_TOKEN, "TOKEN_DEVICE_A") != 0;
    if (wifiConfigured) {
        WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
    } else {
        Serial.println("[A][CONFIG] Dien Wi-Fi trong include/board_a_secrets.h.");
    }
    if (!cloudConfigured) {
        Serial.println("[A][CONFIG] Dien token Device A de gui len CoreIOT.");
    }
    if (board_config::EspNowEnabled &&
        xTaskCreate(espnow_sender, "ESP-NOW Sender", 4096, nullptr, 1, nullptr) != pdPASS) {
        Serial.println("[A][ESP-NOW] Khong tao duoc task gui.");
    } else if (!board_config::EspNowEnabled) {
        Serial.println("[A][ESP-NOW] Chua bat. Dien MAC B va bat EspNowEnabled khi ghep T06.");
    }
    wifiClient.setTimeout(2);
    mqtt.setServer(board_config::MqttHost, board_config::MqttPort);
    mqtt.setSocketTimeout(2);
    mqtt.setKeepAlive(30);
    if (!mqtt.setBufferSize(512)) {
        Serial.println("[A][FATAL] Khong cap phat duoc MQTT buffer.");
        vTaskDelete(nullptr);
        return;
    }

    uint32_t mqttSequence = 0;
    uint32_t lastPublishAttempt = 0;
    bool wasMqttConnected = false;
    for (;;) {
        const SensorSample sample = latestSample();
        if (wifiConfigured) {
            connectMqttIfNeeded(cloudConfigured);
            mqtt.loop();
        }
        const bool connected = mqtt.connected();
        if (connected && !wasMqttConnected) {
            mqttSequence = 0;  // Gửi lại snapshot mới nhất còn hạn sau khi nối lại.
        }
        wasMqttConnected = connected;
        if (connected && sampleIsFresh(sample, millis()) &&
            sample.sequence != mqttSequence &&
            static_cast<uint32_t>(millis() - lastPublishAttempt) >= 1000) {
            lastPublishAttempt = millis();
            if (publishSample(sample)) {
                mqttSequence = sample.sequence;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
