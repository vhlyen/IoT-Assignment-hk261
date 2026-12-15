# Board A — đo nhiệt độ và gửi dữ liệu

Bản bàn giao 09/12/2026, firmware A 1.0.2. Đọc README.md ở thư mục ngoài cùng BTL_IoT_261_Full để làm theo từng chặng; file này tóm tắt việc riêng của người A.

## Mở và cấu hình

1. VS Code > Open Folder > Board_A_PlatformIO.
2. Copy include/board_a_secrets.example.h thành include/board_a_secrets.h.
3. Điền Wi-Fi và token Room Sensor A.
4. BOARD_A_PEER_MAC là MAC Station B; chưa có thì giữ 0 để thử MQTT trước.
5. DHT20 vào I2C1, LCD vào I2C2: cùng GPIO11/12.
6. A không cần hai nút vật lý hoặc hai đầu ra GPIO10/17 như source Arduino cũ.

## Environment

| Chọn trong Project Tasks | Tác dụng |
|---|---|
| yolo_uno | DHT20 thật, số đo mỗi 5 giây |
| yolo_uno_test | Giả lập 27.5°C/60%, source=test |
| yolo_uno_sequence | Giả lập 29→33→31→29, mỗi 5 giây |
| yolo_uno_modbus | Đọc Modbus, cần thông số model/cảm biến thật |

Build/Upload/Monitor trên đúng environment. Monitor 115200, RESET nếu không thấy log boot.

    pio run -e yolo_uno_test
    pio run -e yolo_uno_test -t upload
    pio device monitor -b 115200

Sau khi có telemetry 27.5, nạp yolo_uno và so DHT20/LCD/Serial/CoreIOT. Sau khi quay Auto/cảnh báo bằng sequence, nạp lại nguồn thật.

## ESP-NOW

Bên gửi đã bật trong firmware. Khi MAC peer toàn 0, chỉ báo chưa ghép và bỏ gửi radio; đo/MQTT vẫn chạy. Điền MAC B vào secrets A và nạp lại để ghép. B cũng cần MAC A của board này.

A gửi packet chung include/espnow_protocol.h, 24 byte. Giá trị nhiệt độ nhân 100; seq tăng mỗi lượt đo; bootId đổi khi reset. Mẫu lỗi không có cờ TemperatureValid. MAC_ACK không chứng minh quạt đã quay, cần log B nhận và kiểm tra quạt.

## Các file để đọc code

- src/main.cpp: setup và tạo task.
- src/temp_humi_monitor.cpp: DHT20/Modbus/số giả, LCD.
- include/global.h + src/global.cpp: snapshot/mutex giữa các task.
- src/coreiot_client.cpp: kết nối và gửi JSON.
- src/espnow_sender.cpp: queue callback, gửi và retry.
- include/sample_codec.h: chuyển đổi raw Modbus.
- tools/check_contract.cpp: test không cần kit.

Mỗi file có comment tiếng Việt. Không giữ mutex khi chờ mạng hoặc I2C.

## Dữ liệu CoreIOT

temperature, humidity, sensorValid, humidityValid, sampleSource, sampleSeq, sampleAgeMs, firmwareVersion.

Đọc lỗi gửi sensorValid=false và bỏ temperature; server có thể còn giữ số cũ. sampleAgeMs là tuổi mẫu lúc A gửi, không phải độ trễ từ board tới dashboard. Topic v1/devices/me/telemetry; token là username MQTT.

Source test được đánh dấu rõ, không dùng số giả làm minh chứng cảm biến thật. T02 cần phần cứng Modbus, DHT20 không tính là RS485.

## Hướng dẫn sâu

- Thứ tự ghép hệ thống: README ở thư mục ngoài cùng.
- Modbus: docs/Modbus_RS485.md trong project này.
- Bộ quy tắc kiểm thử và kết quả build: TEST_RESULTS.md ở thư mục ngoài cùng.
- CoreIOT: coreiot/README.md ở thư mục ngoài cùng.

Các guide trong docs cũ đã được thay bằng ghi chú dẫn tới hướng dẫn bàn giao mới, để tránh trộn cấu hình hai phiên bản.
