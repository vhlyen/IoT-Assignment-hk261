// Máy trạng thái OTA. Các cờ/phép đếm dưới đây chỉ được truy cập bởi task MQTT; xem src/mqtt_ota.cpp.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <mbedtls/sha256.h>

class MqttOta {
public:
    explicit MqttOta(PubSubClient& client);
    void begin();
    void onConnected();
    void onDisconnected();
    void requestMetadata();
    void handleMetadata(JsonObjectConst metadata);
    bool handleChunk(const char* topic, uint8_t* data, size_t length);
    void tick();
private:
    void setStatus(const char* state, const char* error = "");
    bool publishStatus();
    void fail(const char* error);
    void complete();
    PubSubClient& mqtt_;
    mbedtls_sha256_context hash_{};
    // Các cờ: đang tính hash / đang tải / đang chờ chunk / cần xin metadata.
    bool hashing_ = false;
    bool active_ = false;
    bool awaiting_ = false;
    bool metadataNeeded_ = false;
    bool statusDirty_ = false;
    bool attempted_ = false;
    bool rebootPending_ = false;
    uint32_t rebootAt_ = 0;
    uint32_t metadataAt_ = 0;
    uint32_t metadataAttemptAt_ = 0;
    uint32_t lastStatusAttempt_ = 0;
    uint32_t lastAttemptAt_ = 0;
    // requestId đổi mỗi phiên tải; chunk tăng từ 0, chỉ nhận đúng chunk đang chờ.
    uint32_t requestId_ = 0;
    uint32_t chunk_ = 0;
    uint32_t written_ = 0;
    uint32_t total_ = 0;
    uint32_t targetPartition_ = 0;
    uint32_t chunkRequestedAt_ = 0;
    uint8_t chunkAttempts_ = 0;
    char targetVersion_[40]{};
    char title_[64]{};
    char checksum_[65]{};
    // Lưu ảnh đã boot nhưng sai version để không flash lặp mãi cùng ảnh đó.
    char blockedChecksum_[65]{};
    char state_[24] = "UPDATED";
    char error_[96]{};
};
