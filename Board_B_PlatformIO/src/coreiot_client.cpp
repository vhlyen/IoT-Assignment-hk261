/*
 * MQTT/COREIOT CHO B
 * Chỉ task coreiot_task sở hữu PubSubClient. Web và task quạt không gọi mqtt trực tiếp.
 * Mất server có thể làm task này chờ socket; task quạt/ESP-NOW/web vẫn chạy độc lập.
 */
#include "coreiot_client.h"
#include "board_config.h"
#include "espnow_receiver.h"
#include "fan_control.h"
#include "mqtt_ota.h"
#include "protocol_utils.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <atomic>
#include <cstring>
#include <cstdio>

namespace {
WiFiClient socketClient;
PubSubClient mqtt(socketClient);
MqttOta ota(mqtt);
std::atomic<bool> connected{false};
uint32_t lastMqttAttempt = 0;
uint32_t lastWifiAttempt = 0;
uint32_t sentRevision = 0;
uint32_t lastTelemetryAt = 0;
bool lastWifiConnected = false;
bool previousMqtt = false;

// Đóng gói JSON trong buffer có giới hạn. Ép con trỏ uint8_t để dùng đúng overload có độ dài, không nhầm thành publish có retained=true.
bool publishDocument(const char* topic, const JsonDocument& doc) {
    char payload[1400];
    if (doc.overflowed() || measureJson(doc) >= sizeof(payload)) return false;
    const size_t length = serializeJson(doc, payload, sizeof(payload));
    return mqtt.publish(topic, reinterpret_cast<const uint8_t*>(payload), length);
}
// Giải mã method/params của RPC. setFan chỉ nhận boolean; setMode chỉ nhận chuỗi.
// Không chuyển chuỗi "true" hoặc số 1 thành boolean để tránh lệnh ngoài hợp đồng.
void handleRpc(uint32_t request, JsonObjectConst message) {
    const char* method = message["method"].is<const char*>() ? message["method"].as<const char*>() : "";
    JsonVariantConst params = message["params"];
    StaticJsonDocument<1024> response;
    const char* error = nullptr;
    fan_policy::Error result = fan_policy::Error::None;
    bool stateReply = true;
    if (std::strcmp(method, "setFan") == 0) {
        if (!params.is<bool>()) error = "params_must_be_boolean";
        else result = commandFan(params.as<bool>());
    } else if (std::strcmp(method, "setMode") == 0) {
        const char* mode = params.is<const char*>() ? params.as<const char*>() : "";
        if (std::strcmp(mode, "manual") == 0)
            result = commandMode(fan_policy::Mode::Manual);
        else if (std::strcmp(mode, "auto") == 0)
            result = commandMode(fan_policy::Mode::Auto);
        else
            error = "params_must_be_manual_or_auto";
    } else if (std::strcmp(method, "getFan") == 0) {
        response.set(fanState().fanOn);
        stateReply = false;
    } else if (std::strcmp(method, "getMode") == 0) {
        response.set(fan_policy::modeName(fanState().mode));
        stateReply = false;
    } else if (std::strcmp(method, "getState") != 0) {
        error = "unknown_method";
    }
    if (result != fan_policy::Error::None) error = fan_policy::errorName(result);
    if (stateReply) {
        JsonObject object = response.to<JsonObject>();
        writeStateJson(object);
        object["ok"] = error == nullptr;
        if (error != nullptr) object["error"] = error;
    }
    char topic[80];
    snprintf(topic, sizeof(topic), "v1/devices/me/rpc/response/%lu",
             static_cast<unsigned long>(request));
    publishDocument(topic, response);
    Serial.printf("[B][RPC] %s -> %s\n", method[0] ? method : "(missing)",
                  error ? error : "OK");
    lastTelemetryAt = millis() - board_config::TelemetryIntervalMs;
}
// Callback MQTT: phân biệt chunk firmware NHỊ PHÂN trước khi thử parse JSON.
// JSON sau đó được chia cho RPC hoặc thuộc tính OTA; payload không phải chuỗi luôn có NUL.
void onMessage(char* topic, uint8_t* payload, unsigned int length) {
    if (ota.handleChunk(topic, payload, length)) return;
    if (length > 1400) {
        Serial.println("[B][MQTT] Bo JSON qua dai.");
        return;
    }
    StaticJsonDocument<2048> doc;
    if (deserializeJson(doc, static_cast<const uint8_t*>(payload), length) ||
        !doc.is<JsonObject>()) {
        Serial.println("[B][MQTT] Bo JSON sai dinh dang.");
        return;
    }
    uint32_t request = 0;
    if (protocol_utils::rpcRequest(topic, request)) {
        handleRpc(request, doc.as<JsonObjectConst>());
    } else if (std::strcmp(topic, "v1/devices/me/attributes") == 0) {
        // Shared update có thể chỉ có một key: xin lại snapshot để không ghép metadata của hai package.
        if (doc.containsKey("fw_title") || doc.containsKey("fw_version") ||
            doc.containsKey("fw_checksum") || doc.containsKey("fw_size"))
            ota.requestMetadata();
    } else if (std::strcmp(topic, "v1/devices/me/attributes/response/100") == 0) {
        if (doc["shared"].is<JsonObject>())
            ota.handleMetadata(doc["shared"].as<JsonObjectConst>());
    }
}
// Đăng ký lại sau MỖI lần MQTT nối lại; phiên cũ không bảo đảm còn subscription.
// QoS 1 ở chiều nhận có thể tạo bản tin lặp; gói OTA có requestId/index để lọc.
bool subscribeAll() {
    return mqtt.subscribe("v1/devices/me/rpc/request/+", 1) &&
           mqtt.subscribe("v1/devices/me/attributes", 1) &&
           mqtt.subscribe("v1/devices/me/attributes/response/+", 1) &&
           (!board_config::OtaEnabled || mqtt.subscribe("v2/fw/response/+/chunk/+", 1));
}
// Kết nối Wi-Fi/MQTT có lịch thử lại, không dùng vòng while chờ vô hạn.
// Client ID gắn MAC chip để A/B không đá phiên MQTT của nhau.
void maintainConnections(bool wifiConfigured, bool cloudConfigured) {
    if (!wifiConfigured) return;
    const uint32_t now = millis();
    if (WiFi.status() != WL_CONNECTED) {
        if (mqtt.connected()) mqtt.disconnect();
        if (static_cast<uint32_t>(now - lastWifiAttempt) >= board_config::WifiRetryMs) {
            lastWifiAttempt = now;
            WiFi.reconnect();
        }
        lastWifiConnected = false;
        return;
    }
    if (!lastWifiConnected) {
        Serial.printf("[B][WIFI] IP=%s channel=%d MAC=%s\n",
                      WiFi.localIP().toString().c_str(), WiFi.channel(),
                      WiFi.macAddress().c_str());
        Serial.printf("[B][WEB] http://%s/\n", WiFi.localIP().toString().c_str());
        lastWifiConnected = true;
    }
    if (!cloudConfigured || mqtt.connected() ||
        static_cast<uint32_t>(now - lastMqttAttempt) < board_config::MqttRetryMs) return;
    lastMqttAttempt = now;
    char clientId[32];
    snprintf(clientId, sizeof(clientId), "BoardB-%012llX",
             static_cast<unsigned long long>(ESP.getEfuseMac()));
    if (mqtt.connect(clientId, COREIOT_TOKEN, nullptr) && subscribeAll()) {
        connected.store(true);
        Serial.println("[B][MQTT] Da ket noi va dang ky RPC/OTA.");
        sentRevision = 0;
        ota.onConnected();
    } else {
        Serial.printf("[B][MQTT] Ket noi/dang ky that bai state=%d.\n", mqtt.state());
        mqtt.disconnect();
    }
}
// Gửi trạng thái B thực sự đang giữ, không gửi lại giá trị nút trên dashboard.
// Nhiệt độ B nhận gọi sourceTemperature; key temperature chính thuộc Device A.
bool publishState() {
    StaticJsonDocument<1024> doc;
    writeStateJson(doc.to<JsonObject>(), true);
    doc["espNowReady"] = espNowReady();
    doc["wifiRssi"] = WiFi.RSSI();
    const bool ok = publishDocument("v1/devices/me/telemetry", doc);
    if (ok) Serial.printf("[B][MQTT] fanOn=%d mode=%s firmware=%s\n",
                          doc["fanOn"].as<bool>(), doc["mode"].as<const char*>(),
                          board_config::FirmwareVersion);
    return ok;
}
}  // namespace

// Cờ atomic để web đọc tình trạng MQTT mà không truy cập PubSubClient từ task khác.
bool coreiotConnected() { return connected.load(); }
// Khởi động MQTT, xử lý callback, tiến trình OTA và telemetry trong một task.
// Gửi ngay khi revision đổi, gửi nhắc lại mỗi 5 giây; không spam ở mỗi vòng 10 ms.
void coreiot_task(void*) {
    const bool wifiConfigured = WIFI_NAME[0] && std::strcmp(WIFI_NAME, "YOUR_WIFI_SSID") != 0;
    const bool cloudConfigured = COREIOT_TOKEN[0] &&
                                std::strcmp(COREIOT_TOKEN, "TOKEN_DEVICE_B") != 0;
    if (!cloudConfigured)
        Serial.println("[B][CONFIG] Dien token Fan Control B trong board_b_secrets.h.");
    socketClient.setTimeout(2);
    mqtt.setServer(board_config::MqttHost, board_config::MqttPort);
    mqtt.setCallback(onMessage);
    mqtt.setKeepAlive(30);
    mqtt.setSocketTimeout(2);
    if (!mqtt.setBufferSize(2048)) {
        Serial.println("[B][FATAL] Khong cap phat duoc MQTT buffer.");
        vTaskDelete(nullptr);
        return;
    }
    ota.begin();
    uint32_t lastPublishAttempt = 0;
    for (;;) {
        if (previousMqtt && !mqtt.connected()) {
            connected.store(false);
            ota.onDisconnected();
            previousMqtt = false;
        }
        maintainConnections(wifiConfigured, cloudConfigured);
        if (mqtt.connected()) mqtt.loop();
        const bool nowConnected = mqtt.connected();
        connected.store(nowConnected);
        if (!nowConnected && previousMqtt) ota.onDisconnected();
        previousMqtt = nowConnected;
        ota.tick();
        if (nowConnected) {
            const auto state = fanState();
            const uint32_t now = millis();
            if ((state.revision != sentRevision ||
                 static_cast<uint32_t>(now - lastTelemetryAt) >= board_config::TelemetryIntervalMs) &&
                static_cast<uint32_t>(now - lastPublishAttempt) >= 250) {
                lastPublishAttempt = now;
                if (publishState()) {
                    sentRevision = state.revision;
                    lastTelemetryAt = now;
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
