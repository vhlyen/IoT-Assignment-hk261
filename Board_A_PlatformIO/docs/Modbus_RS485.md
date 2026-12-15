# Cấu hình cảm biến Modbus cho Board A

Lấy model và datasheet của cảm biến RS485 Modbus RTU trước khi chọn yolo_uno_modbus.

| Theo datasheet/phần cứng | Sửa trong include/board_config.h |
|---|---|
| UART RX/TX còn trống | Rs485Rx, Rs485Tx |
| Chân chuyển chiều, hoặc tự chuyển chiều | Rs485Direction, -1 cho module tự động |
| Địa chỉ thiết bị | ModbusSlaveId |
| Baud, parity, stop bits | ModbusBaud, ModbusSerialFormat |
| Input register hoặc Holding register | ModbusInputRegisters; true = FC04, false = FC03 |
| Offset thanh ghi nhiệt độ | ModbusTemperatureRegister, bắt đầu 0 |
| Kiểu số | TemperatureDataType |
| Hệ số và bù | ModbusScale, ModbusOffset |

Các kiểu hỗ trợ gồm Signed16, Unsigned16, Float32HighWordFirst và Float32LowWordFirst. Float32 đọc hai thanh ghi. Code áp dụng nhiệt độ = raw * scale + offset.

Ví dụ signed 16 bit, đơn vị 0.1 °C thì chọn Signed16, scale 0.1f, offset 0.0f. raw 287 đổi thành 28.7 °C. Với Float32 trả trực tiếp °C, scale thường là 1.0f. Kiểm tra theo model thực tế.

Địa chỉ dạng 30001/40001 thường chỉ loại thanh ghi; cần tra cách chuyển sang offset trong datasheet. Dùng UART tới transceiver tương thích mức logic, cặp A/B theo tài liệu, nguồn cảm biến đúng định mức và mass tham chiếu theo hướng dẫn thiết bị.

Nếu DE và /RE nối chung, Rs485Direction được đặt HIGH lúc phát và LOW lúc nhận. Module tự chuyển chiều đặt -1. Chọn GPIO không trùng I2C 11/12, USB và chân flash/PSRAM.

    pio run -e yolo_uno_modbus
    pio run -e yolo_uno_modbus -t upload
    pio device monitor -b 115200

Xem raw và °C trên Serial rồi kiểm tra sampleSource modbus và sensorValid true trên CoreIOT. Nếu lỗi, ghi mã hex và so nguồn, A/B, ID, baud/parity, FC03/04 và offset. ModbusMaster mặc định chờ phản hồi tối đa khoảng 2 giây mỗi lượt.

Model chưa có trong source nhóm gửi. UART, register và scale vì vậy đang biểu thị chưa cấu hình, và firmware báo rõ trên Serial. Ghi nhận T02 hoàn thành sau khi đọc và demo được cảm biến Modbus thật.
