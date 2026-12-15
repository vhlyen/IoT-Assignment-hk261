/*
 * ĐO CẢM BIẾN VÀ HIỂN THỊ LCD TRÊN A
 * Một environment chọn đúng một nguồn đo: DHT20 thật, Modbus RS485 hoặc số giả.
 * DHT20/LCD cùng Wire. Chỉ task này dùng I2C, tránh truy cập bus từ nhiều task.
 * Mỗi lượt đọc đều có seq và cờ hợp lệ; đo lỗi không làm dừng task mãi mãi.
 */
#include "temp_humi_monitor.h"
#include "board_config.h"
#include "global.h"
#include "sample_codec.h"

#include <Wire.h>
#include <DHT20.h>
#include <ModbusMaster.h>
#include <driver/gpio.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
DHT20 dht20(&Wire);
hd44780_I2Cexp lcd;
bool lcdReady = false;

#if BOARD_A_SAMPLE_SOURCE == 1
HardwareSerial rs485(1);
ModbusMaster modbus;
bool modbusReady = false;

// Với transceiver DE và /RE nối chung, HIGH để phát yêu cầu. Module tự chuyển chiều bỏ qua.
void enableTransmission() {
    if (board_config::Rs485Direction >= 0) {
        digitalWrite(board_config::Rs485Direction, HIGH);
    }
}

// Đưa transceiver về nhận ngay khi gửi xong, để không bỏ phản hồi của slave.
void enableReception() {
    if (board_config::Rs485Direction >= 0) {
        digitalWrite(board_config::Rs485Direction, LOW);
    }
}

// Chặn chân đang dùng cho bus I2C; nhóm vẫn phải đối chiếu flash/USB và sơ đồ thực tế.
bool reservedPin(int pin) {
    return pin == board_config::I2cSda || pin == board_config::I2cScl;
}

// Không đoán register/scale khi chưa có model. Cấu hình thiếu -> báo Serial và mẫu invalid.
// Float32 cần hai register liên tiếp; địa chỉ và kiểu đọc FC03/FC04 lấy từ datasheet.
void beginModbus() {
    using namespace board_config;
    const bool float32 = TemperatureDataType == ModbusDataType::Float32HighWordFirst ||
                         TemperatureDataType == ModbusDataType::Float32LowWordFirst;
    const int lastRegister = float32 ? 65534 : 65535;
    if (Rs485Rx < 0 || Rs485Tx < 0 || Rs485Rx == Rs485Tx ||
        Rs485Rx == Rs485Direction || Rs485Tx == Rs485Direction ||
        !GPIO_IS_VALID_GPIO(Rs485Rx) || !GPIO_IS_VALID_OUTPUT_GPIO(Rs485Tx) ||
        reservedPin(Rs485Rx) || reservedPin(Rs485Tx) ||
        (Rs485Direction >= 0 &&
         (!GPIO_IS_VALID_OUTPUT_GPIO(Rs485Direction) || reservedPin(Rs485Direction))) ||
        ModbusTemperatureRegister < 0 || ModbusTemperatureRegister > lastRegister ||
        ModbusSlaveId < 1 || ModbusSlaveId > 247 || !std::isfinite(ModbusScale)) {
        Serial.println("[A][MODBUS] Dien chan UART, register va scale theo datasheet.");
        return;
    }
    if (Rs485Direction >= 0) {
        pinMode(Rs485Direction, OUTPUT);
        enableReception();
    }
    rs485.begin(ModbusBaud, ModbusSerialFormat, Rs485Rx, Rs485Tx);
    modbus.begin(ModbusSlaveId, rs485);
    modbus.preTransmission(enableTransmission);
    modbus.postTransmission(enableReception);
    modbusReady = true;
    Serial.println("[A][MODBUS] UART san sang.");
}

// Hỏi đúng số register rồi đổi signed/unsigned/Float32, scale và offset.
// Timeout/mã lỗi được ghi Serial; không sử dụng buffer phản hồi cũ làm số đo mới.
bool readModbus(SensorSample& sample) {
    using namespace board_config;
    if (!modbusReady) {
        return false;
    }
    const bool float32 = TemperatureDataType == ModbusDataType::Float32HighWordFirst ||
                         TemperatureDataType == ModbusDataType::Float32LowWordFirst;
    const uint16_t count = float32 ? 2 : 1;
    const uint8_t result = ModbusInputRegisters
                              ? modbus.readInputRegisters(ModbusTemperatureRegister, count)
                              : modbus.readHoldingRegisters(ModbusTemperatureRegister, count);
    if (result != ModbusMaster::ku8MBSuccess) {
        Serial.printf("[A][MODBUS] Loi 0x%02X. Kiem tra ID, baud, A/B va register.\n", result);
        return false;
    }
    const uint16_t words[] = {modbus.getResponseBuffer(0),
                             count == 2 ? modbus.getResponseBuffer(1) : uint16_t(0)};
    sample_codec::RegisterType type = sample_codec::RegisterType::Signed16;
    switch (TemperatureDataType) {
        case ModbusDataType::Signed16: break;
        case ModbusDataType::Unsigned16:
            type = sample_codec::RegisterType::Unsigned16;
            break;
        case ModbusDataType::Float32HighWordFirst:
            type = sample_codec::RegisterType::Float32HighFirst;
            break;
        case ModbusDataType::Float32LowWordFirst:
            type = sample_codec::RegisterType::Float32LowFirst;
            break;
    }
    sample.temperature = sample_codec::decodeRegisters(words, type, ModbusScale, ModbusOffset);
    Serial.printf("[A][MODBUS] raw=0x%04X 0x%04X -> %.2f C\n",
                  words[0], words[1], sample.temperature);
    return sample_codec::temperatureValid(sample.temperature);
}
#endif

// LCD hiện đúng nguồn đang chọn. Thiếu/khởi tạo LCD lỗi thì bỏ qua, MQTT vẫn tiếp tục.
void showSample(const SensorSample& sample) {
    if (!lcdReady) {
        return;
    }
    char line[40];
    lcd.setCursor(0, 0);
    if (!sample.valid) {
        lcd.print("Loi cam bien    ");
        lcd.setCursor(0, 1);
        lcd.print("Xem Serial log  ");
        return;
    }
    snprintf(line, sizeof(line), "Nhiet:%6.1f C", sample.temperature);
    lcd.print(line);
    for (size_t i = strlen(line); i < 16; ++i) {
        lcd.print(' ');
    }
    lcd.setCursor(0, 1);
    if (sample.humidityValid) {
        snprintf(line, sizeof(line), "Do am:%6.1f %%", sample.humidity);
        lcd.print(line);
        for (size_t i = strlen(line); i < 16; ++i) {
            lcd.print(' ');
        }
    } else {
        lcd.print("Modbus RS485    ");
    }
}
}  // namespace

// Khởi tạo Wire/LCD/cảm biến rồi lấy mẫu khoảng 5 giây/lượt.
// vTaskDelayUntil giữ lịch lấy mẫu; chỉ giữ mutex ở hàm storeSample, không giữ trong khi đo.
void temp_humi_monitor(void*) {
    Wire.begin(board_config::I2cSda, board_config::I2cScl);
    Wire.setTimeOut(50);
    delay(300);
    if (board_config::LcdEnabled) {
        lcdReady = lcd.begin(16, 2) == 0;
        if (lcdReady) {
            lcd.backlight();
            lcd.clear();
        } else {
            Serial.println("[A][LCD] Khong tim thay LCD. Van tiep tuc doc/gui du lieu.");
        }
    }

#if BOARD_A_SAMPLE_SOURCE == 0
    if (!dht20.begin()) {
        Serial.println("[A][DHT20] Chua thay cam bien, se thu lai moi chu ky.");
    }
#elif BOARD_A_SAMPLE_SOURCE == 1
    beginModbus();
#else
    Serial.println("[A][TEST] Gia lap dang bat; xem sampleSource tren CoreIOT.");
#endif

    uint32_t sequence = 0;
    TickType_t lastWake = xTaskGetTickCount();
    for (;;) {
        SensorSample sample{NAN, NAN, ++sequence, millis(),
                            SampleSource::Dht20, false, false};

#if BOARD_A_SAMPLE_SOURCE == 0
        const int status = dht20.read();
        if (status == DHT20_OK) {
            sample.temperature = dht20.getTemperature();
            sample.humidity = dht20.getHumidity();
            sample.valid = sample_codec::temperatureValid(sample.temperature) &&
                           sample.temperature >= -40.0f && sample.temperature <= 80.0f;
            sample.humidityValid = std::isfinite(sample.humidity) &&
                                   sample.humidity >= 0.0f && sample.humidity <= 100.0f;
        } else {
            Serial.printf("[A][DHT20] Loi doc %d. Mau nay khong co nhiet do hop le.\n", status);
        }
#elif BOARD_A_SAMPLE_SOURCE == 1
        sample.source = SampleSource::Modbus;
        sample.valid = readModbus(sample);
#else
        sample.source = SampleSource::Test;
        const size_t count = sizeof(board_config::TestTemperatures) /
                             sizeof(board_config::TestTemperatures[0]);
        sample.temperature = board_config::TestSequenceEnabled
                                 ? board_config::TestTemperatures[(sample.sequence - 1) % count]
                                 : board_config::TestTemperature;
        sample.humidity = board_config::TestHumidity;
        sample.valid = sample_codec::temperatureValid(sample.temperature);
        sample.humidityValid = std::isfinite(sample.humidity) &&
                               sample.humidity >= 0 && sample.humidity <= 100;
#endif
        sample.capturedAtMs = millis();
        storeSample(sample);
        Serial.printf("[A][SENSOR] seq=%lu source=%s valid=%d temperature=%.2f humidity=%.2f\n",
                      static_cast<unsigned long>(sample.sequence), sourceName(sample.source),
                      sample.valid, sample.temperature, sample.humidity);
        showSample(sample);
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(board_config::SampleIntervalMs));
    }
}
