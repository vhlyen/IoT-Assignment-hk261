/*
 * CẤU HÌNH BOARD A
 * Wi-Fi/token/MAC peer nhập trong board_a_secrets.h. Các tùy chọn phần cứng ở đây.
 * yolo_uno dùng DHT20 thật; test/sequence dùng số giả; modbus dùng UART RS485.
 * Chọn một nguồn đo qua environment, không ghép hai nguồn vào cùng key trong một lượt.
 */
#pragma once

#include <Arduino.h>
#include <cstdint>
#include <limits>

#if __has_include("board_a_secrets.h")
#include "board_a_secrets.h"
#else
#include "board_a_secrets.example.h"
#endif

// 0 = DHT20 thật, 1 = Modbus RS485, 2 = giả lập.
// Environment trong platformio.ini chọn giá trị này khi biên dịch.
#ifndef BOARD_A_SAMPLE_SOURCE
#define BOARD_A_SAMPLE_SOURCE 0
#endif

static_assert(BOARD_A_SAMPLE_SOURCE >= 0 && BOARD_A_SAMPLE_SOURCE <= 2,
              "BOARD_A_SAMPLE_SOURCE must be 0, 1 or 2.");

// secrets có thể định nghĩa MAC peer; không cần sửa code task để ghép hai board.
#ifndef BOARD_A_PEER_MAC
#define BOARD_A_PEER_MAC {0, 0, 0, 0, 0, 0}
#endif
#ifndef BOARD_A_TEST_SEQUENCE
#define BOARD_A_TEST_SEQUENCE 0
#endif

namespace board_config {
constexpr const char* FirmwareVersion = "1.0.2";
constexpr const char* MqttHost = "app.coreiot.io";
constexpr uint16_t MqttPort = 1883;
constexpr uint32_t SampleIntervalMs = 5000;
constexpr uint32_t MaxSampleAgeMs = 15000;
constexpr uint32_t MqttRetryMs = 5000;
constexpr uint32_t WifiRetryMs = 15000;

// DHT20 và LCD dùng cùng bus I2C; GPIO giữ theo sketch đã chạy.
constexpr int I2cSda = 11;
constexpr int I2cScl = 12;
constexpr bool LcdEnabled = true;

// Dữ liệu giả cố định 27.5°C hoặc dãy test. Dùng environment sequence để bật dãy.
constexpr bool TestSequenceEnabled = BOARD_A_TEST_SEQUENCE != 0;
constexpr float TestTemperatures[] = {29.0f, 33.0f, 31.0f, 29.0f};
constexpr float TestTemperature = 27.5f;
constexpr float TestHumidity = 60.0f;

// T06: nhập MAC Station B vào BOARD_A_PEER_MAC trong secrets A.
// MAC toàn 0 sẽ báo chưa ghép; không làm dừng đo/MQTT. Hai board cần cùng channel.
constexpr bool EspNowEnabled = true;
constexpr uint8_t BoardBMac[6] = BOARD_A_PEER_MAC;
constexpr uint8_t OfflineWifiChannel = 1;
constexpr uint32_t EspNowRetryMs = 250;
constexpr uint8_t EspNowMaxAttempts = 3;

enum class ModbusDataType { Signed16, Unsigned16, Float32HighWordFirst,
                            Float32LowWordFirst };

// T02: điền theo model thật. -1/NaN biểu thị CHƯA cấu hình, không phải giá trị demo.
constexpr int Rs485Rx = -1;
constexpr int Rs485Tx = -1;
constexpr int Rs485Direction = -1;  // -1 nếu transceiver tự chuyển chiều
constexpr uint8_t ModbusSlaveId = 1;
constexpr uint32_t ModbusBaud = 9600;
constexpr uint32_t ModbusSerialFormat = SERIAL_8N1;
constexpr bool ModbusInputRegisters = true;  // true đọc input registers FC04; false đọc holding FC03
constexpr int ModbusTemperatureRegister = -1;  // Offset bắt đầu 0, không tự nhập số 30001/40001
constexpr ModbusDataType TemperatureDataType = ModbusDataType::Signed16;
constexpr float ModbusScale = std::numeric_limits<float>::quiet_NaN();
constexpr float ModbusOffset = 0.0f;
}  // namespace board_config
