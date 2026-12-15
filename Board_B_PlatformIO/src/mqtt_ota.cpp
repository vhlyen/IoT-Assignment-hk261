/*
 * T14 — OTA QUA MQTT
 * Không tải toàn bộ file vào RAM. Mỗi chunk được tính SHA256 rồi ghi vào khe app chưa chạy.
 * Chỉ commit ảnh boot mới khi nhận đủ byte, checksum đúng và Update.end xác nhận ảnh ESP32.
 * File này chỉ được gọi từ task MQTT; khi tải, bộ điều khiển quạt giữ Manual/OFF.
 */
#include "mqtt_ota.h"
#include "board_config.h"
#include "fan_control.h"
#include "protocol_utils.h"
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <algorithm>
#include <cstring>
#include <cstdio>

namespace {
constexpr const char* AttributeRequest = "v1/devices/me/attributes/request/100";
constexpr const char* FirmwareKeys =
    "{\"sharedKeys\":\"fw_title,fw_version,fw_size,fw_checksum,fw_checksum_algorithm\"}";
// Xóa dấu vết lần commit trước trong NVS. Không xóa Wi-Fi/token hoặc dữ liệu khác.
bool clearPending() {
    Preferences storage;
    if (!storage.begin("btl_b_ota", false)) return false;
    storage.remove("target");
    storage.remove("targetHash");
    storage.remove("targetAddr");
    storage.end();
    return true;
}
}  // namespace

// Giữ tham chiếu tới client MQTT do coreiot_task quản lý; không tạo client thứ hai.
MqttOta::MqttOta(PubSubClient& client) : mqtt_(client) {}
// Đọc NVS sau boot: chỉ báo UPDATED khi đúng khe app đích và đúng version.
// Nếu file .bin thực tế khác version khai báo, chặn checksum ảnh đó để tránh lặp flash.
// Nếu chưa boot được khe đích do lần commit bị gián đoạn, không quy kết ảnh đó sai version.
void MqttOta::begin() {
    mbedtls_sha256_init(&hash_);
    Preferences storage;
    if (storage.begin("btl_b_ota", false)) {
        const String pending = storage.getString("target", "");
        const String pendingHash = storage.getString("targetHash", "");
        const uint32_t pendingAddress = storage.getUInt("targetAddr", 0);
        const esp_partition_t* running = esp_ota_get_running_partition();
        String blocked = storage.getString("blockedHash", "");
        if (pending.length() > 0) {
            if (running == nullptr || running->address != pendingAddress) {
                setStatus("FAILED", "previous_update_did_not_boot_target_partition");
            } else if (pending == board_config::FirmwareVersion) {
                setStatus("UPDATED");
                storage.remove("blockedHash");
                blocked = "";
            } else {
                setStatus("FAILED", "version_after_reboot_does_not_match_target");
                if (protocol_utils::sha256Hex(pendingHash.c_str())) {
                    storage.putString("blockedHash", pendingHash);
                    blocked = pendingHash;
                }
            }
            storage.remove("target");
            storage.remove("targetHash");
            storage.remove("targetAddr");
        }
        if (protocol_utils::sha256Hex(blocked.c_str()))
            snprintf(blockedChecksum_, sizeof(blockedChecksum_), "%s", blocked.c_str());
        storage.end();
    }
}
// Khai báo current_fw_title/current_fw_version lên server và xin metadata firmware.
// Title phải trùng package; version phải là version code đang chạy, không lấy từ server rồi tự nhận đã cập nhật.
void MqttOta::onConnected() {
    StaticJsonDocument<256> attributes;
    attributes["current_fw_title"] = board_config::FirmwareTitle;
    attributes["current_fw_version"] = board_config::FirmwareVersion;
    char body[256];
    const size_t length = serializeJson(attributes, body, sizeof(body));
    mqtt_.publish("v1/devices/me/attributes", reinterpret_cast<const uint8_t*>(body), length);
    statusDirty_ = true;
    metadataNeeded_ = board_config::OtaEnabled;
    metadataAttemptAt_ = millis() - 1000;
}
// Mất phiên khi đang tải: abort khe chưa commit, mở khóa điều khiển về Manual/OFF.
void MqttOta::onDisconnected() {
    if (active_) fail("mqtt_disconnected_during_download");
}
// Đánh dấu cần snapshot đầy đủ. Shared attributes có thể chỉ gửi một key vừa đổi.
void MqttOta::requestMetadata() {
    if (board_config::OtaEnabled && !active_ && !rebootPending_)
        metadataNeeded_ = true;
}
// Cập nhật trạng thái cục bộ và đánh dấu cần gửi. Gửi lỗi ngắn, không in token.
void MqttOta::setStatus(const char* state, const char* error) {
    snprintf(state_, sizeof(state_), "%s", state);
    snprintf(error_, sizeof(error_), "%s", error);
    statusDirty_ = true;
    Serial.printf("[B][OTA] %s%s%s\n", state_, error_[0] ? ": " : "", error_);
}
// Gửi fw_state/fw_progress/fw_error. Luôn gửi fw_error kể cả chuỗi rỗng để xóa lỗi cũ trên server.
bool MqttOta::publishStatus() {
    StaticJsonDocument<512> doc;
    doc["fw_state"] = state_;
    doc["current_fw_title"] = board_config::FirmwareTitle;
    doc["current_fw_version"] = board_config::FirmwareVersion;
    doc["firmwareVersion"] = board_config::FirmwareVersion;
    if (targetVersion_[0]) doc["targetFirmwareVersion"] = targetVersion_;
    if (total_) doc["fw_progress"] = static_cast<unsigned>(written_ * 100ULL / total_);
    doc["fw_error"] = error_;  // Xóa lỗi cũ trên server sau khi phục hồi.
    char body[512];
    const size_t length = serializeJson(doc, body, sizeof(body));
    return mqtt_.publish("v1/devices/me/telemetry", reinterpret_cast<const uint8_t*>(body), length);
}
// Dừng phiên tải, hủy dữ liệu chưa commit và giải phóng trạng thái hash.
// Lỗi tải không chuyển boot sang ảnh dở; firmware đang chạy tiếp tục phục vụ Manual.
void MqttOta::fail(const char* error) {
    if (active_) {
        Update.abort();
        active_ = false;
        awaiting_ = false;
        endFailedFirmwareUpdate();
    }
    if (hashing_) {
        mbedtls_sha256_free(&hash_);
        mbedtls_sha256_init(&hash_);
        hashing_ = false;
    }
    lastAttemptAt_ = millis();
    setStatus("FAILED", error);
}
// Kiểm tra title/version/thuật toán/size trước khi bắt đầu ghi flash.
// Chỉ hỗ trợ SHA256; package khác thuật toán phải được tạo lại đúng trên CoreIOT.
// Mọi chuỗi từ server được kiểm tra độ dài và copy trước khi callback tiếp tục publish.
void MqttOta::handleMetadata(JsonObjectConst metadata) {
    if (!board_config::OtaEnabled || active_ || rebootPending_) return;
    const char* title = metadata["fw_title"].is<const char*>() ? metadata["fw_title"].as<const char*>() : "";
    const char* version = metadata["fw_version"].is<const char*>() ? metadata["fw_version"].as<const char*>() : "";
    if (!title[0] || !version[0]) return;  // Chưa có package được gán cho Device này.
    if (std::strcmp(title, board_config::FirmwareTitle) != 0) {
        setStatus("FAILED", "package_title_must_match_BTL_Fan_B");
        return;
    }
    if (std::strcmp(version, board_config::FirmwareVersion) == 0) return;
    if (attempted_ && std::strcmp(version, targetVersion_) == 0 &&
        static_cast<uint32_t>(millis() - lastAttemptAt_) < board_config::OtaRetryCooldownMs)
        return;
    if (std::strlen(title) >= sizeof(title_) || std::strlen(version) >= sizeof(targetVersion_)) {
        setStatus("FAILED", "firmware_title_or_version_too_long");
        return;
    }
    const char* algorithm = metadata["fw_checksum_algorithm"].is<const char*>()
                                ? metadata["fw_checksum_algorithm"].as<const char*>() : "";
    const char* checksum = metadata["fw_checksum"].is<const char*>()
                               ? metadata["fw_checksum"].as<const char*>() : "";
    if ((std::strcmp(algorithm, "SHA256") != 0 && std::strcmp(algorithm, "SHA-256") != 0) ||
        !protocol_utils::sha256Hex(checksum)) {
        setStatus("FAILED", "select_SHA256_checksum_on_server");
        return;
    }
    if (blockedChecksum_[0] && strcasecmp(blockedChecksum_, checksum) == 0) {
        setStatus("FAILED", "package_was_rejected_after_version_mismatch_rebuild_binary");
        return;
    }
    if (!metadata["fw_size"].is<uint32_t>() || metadata["fw_size"].as<uint32_t>() == 0) {
        setStatus("FAILED", "missing_or_invalid_firmware_size");
        return;
    }
    const uint32_t size = metadata["fw_size"].as<uint32_t>();
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    if (next == nullptr || size > next->size) {
        setStatus("FAILED", "firmware_does_not_fit_ota_partition");
        return;
    }
    std::strcpy(title_, title);
    std::strcpy(targetVersion_, version);
    std::strcpy(checksum_, checksum);
    total_ = size;
    targetPartition_ = next->address;
    written_ = chunk_ = 0;
    chunkAttempts_ = 0;
    awaiting_ = false;
    attempted_ = true;
    lastAttemptAt_ = millis();
    requestId_ = esp_random();
    active_ = true;
    beginFirmwareUpdate();
    if (!Update.begin(total_, U_FLASH)) {
        fail("cannot_begin_update_check_partition");
        return;
    }
    if (mbedtls_sha256_starts_ret(&hash_, 0) != 0) {
        fail("cannot_start_SHA256");
        return;
    }
    hashing_ = true;
    setStatus("DOWNLOADING");
}
// Chỉ nhận chunk của đúng requestId và index đang chờ. Bỏ chunk trùng/cũ.
// Độ dài phải bằng min(1024, số byte còn thiếu); không coi payload rỗng là file hợp lệ.
bool MqttOta::handleChunk(const char* topic, uint8_t* data, size_t length) {
    uint32_t request = 0, chunk = 0;
    if (!protocol_utils::chunkTopic(topic, request, chunk)) return false;
    if (!active_ || !awaiting_ || request != requestId_ || chunk != chunk_) return true;
    const uint32_t expected = std::min<uint32_t>(board_config::OtaChunkSize, total_ - written_);
    if (length != expected || data == nullptr) {
        fail("unexpected_firmware_chunk_length");
        return true;
    }
    if (mbedtls_sha256_update_ret(&hash_, data, length) != 0 ||
        Update.write(data, length) != length) {
        fail("flash_write_or_SHA256_failed");
        return true;
    }
    written_ += length;
    ++chunk_;
    chunkAttempts_ = 0;
    awaiting_ = false;
    if (written_ == total_) complete();
    else if (chunk_ % 32 == 0) statusDirty_ = true;
    return true;
}
// Nhận đủ -> so SHA256 -> lưu target version/khe app vào NVS -> commit ảnh -> reboot.
// Chưa gọi Update.end nếu checksum sai. Bản 1.1.0 phải tự xác nhận sau reboot.
void MqttOta::complete() {
    setStatus("DOWNLOADED");
    publishStatus();
    uint8_t digest[32]{};
    if (mbedtls_sha256_finish_ret(&hash_, digest) != 0 ||
        !protocol_utils::checksumMatches(digest, checksum_)) {
        fail("checksum_mismatch");
        return;
    }
    mbedtls_sha256_free(&hash_);
    mbedtls_sha256_init(&hash_);
    hashing_ = false;
    setStatus("VERIFIED");
    publishStatus();
    Preferences storage;
    if (!storage.begin("btl_b_ota", false)) {
        fail("cannot_store_target_version");
        return;
    }
    const size_t saved = storage.putString("target", targetVersion_);
    const size_t hashSaved = storage.putString("targetHash", checksum_);
    const size_t addressSaved = storage.putUInt("targetAddr", targetPartition_);
    storage.end();
    if (saved == 0 || hashSaved == 0 || addressSaved == 0) {
        clearPending();
        fail("cannot_store_target_version");
        return;
    }
    if (!Update.end(false)) {
        clearPending();
        fail("firmware_image_validation_failed");
        return;
    }
    active_ = false;
    awaiting_ = false;
    setStatus("UPDATING");
    publishStatus();
    rebootPending_ = true;
    rebootAt_ = millis() + 1500;
}
// Bước tiến OTA không chờ vô hạn: mỗi chunk timeout 10 giây, tối đa 3 lần.
// Các thao tác publish diễn ra ở vòng task MQTT; bộ điều khiển/quạt vẫn có task riêng.
void MqttOta::tick() {
    const uint32_t now = millis();
    if (rebootPending_) {
        if (static_cast<int32_t>(now - rebootAt_) >= 0) ESP.restart();
        return;
    }
    if (mqtt_.connected() && statusDirty_ &&
        static_cast<uint32_t>(now - lastStatusAttempt_) >= 1000) {
        lastStatusAttempt_ = now;
        if (publishStatus()) statusDirty_ = false;
    }
    if (!board_config::OtaEnabled || !mqtt_.connected()) return;
    if (!active_) {
        if ((metadataNeeded_ ||
             static_cast<uint32_t>(now - metadataAt_) >= board_config::OtaMetadataPollMs) &&
            static_cast<uint32_t>(now - metadataAttemptAt_) >= 1000) {
            metadataAttemptAt_ = now;
            if (mqtt_.publish(AttributeRequest, FirmwareKeys)) {
                metadataAt_ = now;
                metadataNeeded_ = false;
            }
        }
        return;
    }
    if (awaiting_) {
        if (static_cast<uint32_t>(now - chunkRequestedAt_) < board_config::OtaChunkTimeoutMs)
            return;
        awaiting_ = false;
    }
    if (chunkAttempts_ >= board_config::OtaMaxChunkAttempts) {
        fail("firmware_chunk_timeout");
        return;
    }
    char topic[96];
    char size[12];
    snprintf(topic, sizeof(topic), "v2/fw/request/%lu/chunk/%lu",
             static_cast<unsigned long>(requestId_), static_cast<unsigned long>(chunk_));
    snprintf(size, sizeof(size), "%u", board_config::OtaChunkSize);
    ++chunkAttempts_;
    chunkRequestedAt_ = now;
    awaiting_ = true;
    if (!mqtt_.publish(topic, size)) {
        // Chờ lịch timeout như bình thường, tránh lặp gửi quá nhanh khi socket lỗi.
        Serial.println("[B][OTA] Chunk request publish failed.");
    }
}
