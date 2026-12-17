/*
 * N06 — NHẬT KÝ CHẠY TRÊN BOARD B
 * - observe chỉ phát hiện và đưa bản ghi nhỏ vào queue (không chờ ghi flash).
 * - task riêng gom sự kiện khoảng 1 giây rồi ghi LittleFS, tránh giữ mutex quạt.
 * - 64 dòng gần nhất, hai bản có CRC; không lưu token/Wi-Fi vào nhật ký.
 * - Chưa đồng bộ NTP: lưu bootId + uptime thật, không tự bịa giờ lịch.
 */
#include "event_log.h"
#include "board_config.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <atomic>
#include <ctime>

namespace event_log {
namespace {
const char* paths[] = {"/n06_events_a.bin", "/n06_events_b.bin"};
QueueHandle_t queue = nullptr;
SemaphoreHandle_t mutex = nullptr;
Detector detector(board_config::SensorTimeoutMs, board_config::AutoOnCentiC,
                  board_config::AutoOffCentiC);
Image journal{};
int activeBank = -1;
bool filesystemReady = false, saveOk = false, recoveryWarning = false;
uint32_t thisBoot = 0;
std::atomic<uint32_t> dropped{0}, outstanding{0};
std::atomic<bool> hot{false};

bool readBank(int bank, Image& image) {
    File file = LittleFS.open(paths[bank], "r");
    if (!file || file.size() != sizeof(Image)) return false;
    const size_t got = file.read(reinterpret_cast<uint8_t*>(&image), sizeof(Image));
    file.close();
    return got == sizeof(Image) && valid(image);
}
bool saveBank(int bank, const Image& image) {
    File file = LittleFS.open(paths[bank], "w");
    if (!file) return false;
    const size_t wrote = file.write(reinterpret_cast<const uint8_t*>(&image), sizeof(Image));
    file.flush();
    file.close();
    // Đọc lại và kiểm tra CRC trước khi coi đây là bản đã lưu thành công.
    Image check{};
    return wrote == sizeof(Image) && readBank(bank, check) &&
           check.header.generation == image.header.generation;
}
}  // namespace

bool begin() {
    mutex = xSemaphoreCreateMutex();
    queue = xQueueCreate(64, sizeof(Record));
    if (!mutex || !queue) {
        Serial.println("[B][N06] Khong du RAM; nhat ky khong san sang.");
        return false;
    }
    thisBoot = esp_random();
    // B trước đây chưa dùng vùng filesystem. Lần đầu sẽ tạo LittleFS tại phân
    // vùng spiffs có sẵn, không đổi bảng phân vùng hoặc các khe firmware OTA.
    filesystemReady = LittleFS.begin(true);
    if (filesystemReady) {
        Image a{}, b{};
        const bool hasA = LittleFS.exists(paths[0]), hasB = LittleFS.exists(paths[1]);
        const bool goodA = hasA && readBank(0, a), goodB = hasB && readBank(1, b);
        recoveryWarning = (hasA && !goodA) || (hasB && !goodB);
        if (goodA && (!goodB || !newer(b.header.generation, a.header.generation))) {
            journal = a;
            activeBank = 0;
        } else if (goodB) {
            journal = b;
            activeBank = 1;
        }
        saveOk = activeBank >= 0;
    }
    Serial.printf("[B][N06] filesystem=%d restored=%lu capacity=%u boot=%08lx\n",
                  filesystemReady, static_cast<unsigned long>(journal.header.count),
                  static_cast<unsigned>(Capacity), static_cast<unsigned long>(thisBoot));
    if (!filesystemReady)
        Serial.println("[B][N06] Chi giu RAM; xem canh bao luu tren web.");
    return true;  // Thiếu filesystem vẫn cho xem sự kiện RAM, không báo đã lưu bền.
}

void observe(const fan_policy::State& s, uint32_t now) {
    if (!queue || !mutex) return;
    detector.observe(s, now, [&](Type type) {
        Record r{};
        r.bootId = thisBoot;
        r.uptimeMs = now;
        const time_t epoch = std::time(nullptr);
        if (epoch >= 1704067200 && uint64_t(epoch) <= UINT32_MAX) r.epoch = uint32_t(epoch);
        r.type = uint8_t(type);
        r.mode = uint8_t(s.mode);
        r.reason = uint8_t(s.reason);
        if (s.fanOn) r.flags |= FanIsOn;
        if (s.simulated) r.flags |= Simulated;
        if (s.hasSample) r.flags |= HasSource;
        if (s.hasSample && s.sampleValid && uint32_t(now - s.receivedAtMs) < board_config::SensorTimeoutMs) {
            r.flags |= TemperatureValid;
            r.temperatureCentiC = s.temperatureCentiC;
        }
        // Không chặn vòng điều khiển khi queue đầy. UI báo số sự kiện bị bỏ.
        outstanding.fetch_add(1);
        if (xQueueSend(queue, &r, 0) != pdTRUE) {
            outstanding.fetch_sub(1);
            dropped.fetch_add(1);
        }
    });
    hot.store(detector.hot());
}

bool highTemperature() { return hot.load(); }

void task(void*) {
    if (!mutex || !queue) { vTaskDelete(nullptr); return; }
    bool ntpStarted = false;
    uint32_t dirtyEvents = 0, lastSave = millis();
    for (;;) {
        // configTime không chờ NTP thành công. Nếu mạng chặn NTP, uptime vẫn dùng được.
        if (!ntpStarted && WiFi.status() == WL_CONNECTED) {
            configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
            ntpStarted = true;
        }
        Record r{};
        if (xQueueReceive(queue, &r, pdMS_TO_TICKS(100)) == pdTRUE) {
            xSemaphoreTake(mutex, portMAX_DELAY);
            append(journal, r);
            saveOk = false;
            const uint32_t id = journal.header.nextId - 1;
            xSemaphoreGive(mutex);
            ++dirtyEvents;
            Serial.printf("[B][N06] #%lu %s source=%s\n", static_cast<unsigned long>(id),
                          typeName(Type(r.type)), (r.flags & HasSource)
                              ? ((r.flags & Simulated) ? "test" : "sensor") : "none");
        }
        if (filesystemReady && dirtyEvents && uint32_t(millis() - lastSave) >= 1000) {
            Image copy{};
            xSemaphoreTake(mutex, portMAX_DELAY);
            ++journal.header.generation;
            journal.header.crc = checksum(journal);
            copy = journal;
            xSemaphoreGive(mutex);
            const int next = activeBank == 0 ? 1 : 0;
            const bool ok = saveBank(next, copy);
            xSemaphoreTake(mutex, portMAX_DELAY);
            saveOk = ok;
            xSemaphoreGive(mutex);
            if (ok) {
                activeBank = next;
                outstanding.fetch_sub(dirtyEvents);
                dirtyEvents = 0;
            } else {
                Serial.println("[B][N06] Ghi journal that bai; se thu lai, RAM van con.");
            }
            lastSave = millis();
        }
    }
}

size_t snapshot(Record* out, size_t capacity, Status& status) {
    if (!mutex) return 0;
    xSemaphoreTake(mutex, portMAX_DELAY);
    status.filesystemReady = filesystemReady;
    status.pending = outstanding.load();
    status.saved = saveOk && status.pending == 0;
    status.recoveryWarning = recoveryWarning;
    status.dropped = dropped.load();
    status.bootId = thisBoot;
    status.count = journal.header.count;
    const size_t count = out ? (capacity < status.count ? capacity : status.count) : 0;
    for (size_t i = 0; i < count; ++i) out[i] = journal.records[status.count - 1 - i];
    xSemaphoreGive(mutex);
    return count;
}

void writeRecordJson(JsonObject json, const Record& r) {
    json["id"] = r.id;
    char boot[9];
    snprintf(boot, sizeof(boot), "%08lx", static_cast<unsigned long>(r.bootId));
    json["bootId"] = boot;
    json["uptimeMs"] = r.uptimeMs;
    json["epoch"] = r.epoch;
    json["type"] = typeName(Type(r.type));
    json["mode"] = fan_policy::modeName(fan_policy::Mode(r.mode));
    json["fanOn"] = bool(r.flags & FanIsOn);
    json["reason"] = fan_policy::reasonName(fan_policy::Reason(r.reason));
    json["sampleSource"] = (r.flags & HasSource) ? ((r.flags & Simulated) ? "test" : "sensor") : "none";
    if (r.flags & TemperatureValid) json["temperature"] = r.temperatureCentiC / 100.0f;
    else json["temperature"] = nullptr;
}
}  // namespace event_log
