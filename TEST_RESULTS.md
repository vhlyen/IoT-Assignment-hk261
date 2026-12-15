# Kết quả kiểm tra bộ source bàn giao

Ngày: 09/12/2026. Đây là kết quả kiểm tra bằng công cụ trong môi trường phát triển, không phải biên bản chạy kit/CoreIOT thật.

## Biên dịch firmware

| Board | Environment | Kết quả | Thời gian build đã ghi |
|---|---|---|---|
| A | yolo_uno | SUCCESS | 00:00:05.992 |
| A | yolo_uno_test | SUCCESS | 00:00:54.865 |
| A | yolo_uno_sequence | SUCCESS | 00:00:54.979 |
| A | yolo_uno_modbus | SUCCESS | 00:00:54.540 |
| B | yolo_uno | SUCCESS | 00:00:07.344 |
| B | yolo_uno_fan_test | SUCCESS | 00:00:06.523 |
| B | yolo_uno_led_test | SUCCESS | 00:00:06.943 |
| B | yolo_uno_ota_v110 | SUCCESS | 00:00:06.823 |

Thời gian là thời gian chạy công cụ trong môi trường tạo gói, không phải độ trễ IoT và không dự đoán thời gian tải thư viện trên laptop nhóm.

Công cụ: PlatformIO Core 6.1.18; espressif32 6.12.0; Arduino-ESP32 2.0.17. A: PubSubClient2.8, DHT20 0.3.3, hd44780 1.3.2, ModbusMaster2.0.1. B: PubSubClient2.8, ArduinoJson6.21.5.

Đã kiểm tra thêm bằng MAC unicast giả và cấu hình Modbus mẫu hợp lệ để linker đi qua nhánh ESP-NOW/UART thực: A modbus và B normal đều SUCCESS. Chỉ COMPILE, không nạp hay phát radio. Sau phép thử đã xóa file riêng mẫu và khôi phục UART/register/scale chưa có model.

## Kiểm tra logic

| Kiểm tra | Kết quả | Giới hạn |
|---|---|---|
| Raw Modbus signed/unsigned/Float32 và scale/offset | PASS | Không phát/nhận RS485 thật |
| Packet24 byte, magic/version/flags/giá trị | PASS | Không đo tỷ lệ nhận sóng radio |
| Ánh xạ quạt hai đầu vào, không HIGH/HIGH | PASS | Không đo GPIO/động cơ vật lý |
| Manual/Auto, hysteresis, mẫu lỗi, timeout15s | PASS | Test bộ quy tắc thuần trên máy tính |
| Gói trùng/cũ, A reset, millis tràn | PASS | Chưa thử mất nguồn/AP thật |
| Khóa điều khiển trong OTA, phục hồiManual/OFF | PASS | Không ghi/boot flash OTA |
| Parser topic và chuỗi checksum | PASS | Không tải package từ CoreIOT |
| Script DeviceA/validity/hot/cool/details | PASS | Không tạo alarm/notification server thật |
| JavaScript web qua node --check | PASS | Chưa mở UI trên B thật |
| Python tools qua py_compile | PASS | Không thay cho cấu hình mạng đúng |
| Tool cấu hình: MAC, ký tự đặc biệt, đọc/ghi giữ nguyên | PASS | Dữ liệu giả trong thư mục tạm |
| HeaderA/B giống từng byte | PASS | Nhóm phải giữ đồng bộ nếu sửa tiếp |
| Hai khe OTA căn64KB, không chồng, nằm trong8MB | PASS | Cần xác nhận revision/flash kit thực |

Native C++ dùng -Wall -Wextra -Werror. Test policy/driver được chạy thêm với AddressSanitizer/UndefinedBehaviorSanitizer; kiểm tra rò rỉ heap không được bật trong lượt sanitizer này.

Các file source/header của cả hai board đều có comment. Đã kiểm tra không còn code nút/đầu ra cũ ở A, không còn cấu hình FanGpio một chân trong driver quạt thật của B. LED test một chân là environment riêng, có ghi chú tháo module quạt.

## Những việc chưa xác nhận

- Chưa có kit nối trực tiếp trong lượt tạo gói; chưa quay video phần cứng.
- Chưa xác nhận token hiện hành, Wi-Fi trường, cổng USB, nguồn hoặc dây thực tế.
- Chưa cấu hình dashboard/RuleChain/notification trong tài khoản CoreIOT của lớp từ lượt này.
- Chưa gán/tải/boot OTA qua instance CoreIOT lớp.
- Chưa biết model cảm biến Modbus nên chưa thể chọn UART/register/scale thật.
- Chưa có số đo độ trễ, tỷ lệ mất gói hoặc số liệu thực nghiệm để đưa vào report.

Nhóm dùng docs/TEST_CHECKLIST.md và CSV mẫu để ghi kết quả thật sau buổi nạp. Không chuyển các dòng compile/native PASS thành minh chứng các feature đã nghiệm thu.

## Chạy lại

Từ thư mục ngoài cùng:

    python3 tools/run_checks.py
    python3 tools/run_checks.py --build

Lệnh thứ hai build cả8 environment, không Upload và không kết nối server. Để test kit, dùng đúng từng chặng trong README.
