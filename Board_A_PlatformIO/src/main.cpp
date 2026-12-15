/*
 * ĐIỂM BẮT ĐẦU A — CÙNG CÁCH TẠO TASK NHƯ LAB
 * A không điều khiển quạt hoặc hai nút. Chỉ khởi tạo mutex, task đo và task mạng.
 * Task gửi ESP-NOW được task mạng tạo sau khi Wi-Fi Station đã khởi tạo.
 */
#include <Arduino.h>
#include "board_config.h"
#include "coreiot_client.h"
#include "global.h"
#include "temp_humi_monitor.h"

// Khởi động Serial trước, tạo vùng dữ liệu dùng chung rồi mới cho các task truy cập.
void setup() {
    Serial.begin(115200);
    delay(1500);  // Chờ USB Serial xuất hiện trên macOS; các task sẽ được tạo sau.
    Serial.printf("\n[A] Board A firmware %s source=%d\n",
                  board_config::FirmwareVersion, BOARD_A_SAMPLE_SOURCE);
    sampleMutex = xSemaphoreCreateMutex();
    if (sampleMutex == nullptr) {
        Serial.println("[A][FATAL] Khong tao duoc mutex.");
        return;
    }

    if (xTaskCreate(temp_humi_monitor, "TEMP and HUMI", 6144, nullptr, 1, nullptr)
        != pdPASS) {
        Serial.println("[A][FATAL] Khong tao duoc task cam bien.");
        return;
    }
    if (xTaskCreate(mqtt_telemetry, "MQTT Telemetry", 7168, nullptr, 1, nullptr)
        != pdPASS) {
        Serial.println("[A][FATAL] Khong tao duoc task mang.");
    }
}

// Không đặt việc đo/gửi vào loop nữa. Nhường CPU cho các task bằng delay.
void loop() {
    delay(1000);
}
