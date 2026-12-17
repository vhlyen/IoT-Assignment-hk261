# Kết quả kiểm tra bản N06 1.2.0

## Đã chạy trong môi trường phát triển

- `pio run -e yolo_uno_n06`: **SUCCESS**. ESP32-S3, espressif32 6.12.0, Arduino-ESP32 2.0.17, PubSubClient 2.8.0, ArduinoJson 6.21.5.
- RAM tĩnh: 47.552 / 327.680 byte (14,5%). Flash app: 831.165 / 3.145.728 byte (26,4%). Đây không phải số đo heap/stack lúc board đang chạy.
- `tools/check_logic.cpp`: **PASS** — hồi quy Manual/Auto, hysteresis, timeout, gói trùng/bootId, GPIO hai tín hiệu, khóa OTA và kiểm tra topic/checksum.
- `tools/check_n06.cpp`: **PASS** — phát hiện, chống trùng, hysteresis, mất mẫu/phục hồi, mẫu lỗi, Manual, millis quay vòng, 64 dòng xoay vòng và phát hiện hỏng bằng CRC. Chạy với AddressSanitizer/UndefinedBehaviorSanitizer; tắt LeakSanitizer vì hạn chế môi trường thực thi.
- `node tools/check_dashboard.cjs`: **PASS** — thực thi JavaScript thật nhúng trong firmware trên DOM/fetch giả, kiểm tra trạng thái, nhãn giả lập, lọc sự kiện, lệnh Manual, cảnh báo dữ liệu cũ, liên kết CSV và dùng textContent để không chèn nội dung sự kiện thành HTML.
- `node --check` script nhúng: **PASS**.

## Cần thử trên kit thật

Chưa thể xác nhận GPIO/quạt, Wi-Fi/MQTT/ESP-NOW, NTP, ghi LittleFS, mất nguồn giữa lúc ghi hoặc hiển thị trên trình duyệt của laptop/điện thoại thực tế. Build dùng secrets mẫu, không kết nối thiết bị CoreIOT của người dùng. Không cung cấp binary build với cấu hình mẫu để nạp lên kit; cần copy secrets riêng rồi Build/Upload.

Thực hiện các test A–D trong README_N06.md, đặc biệt đợi “Đã lưu trên board” rồi reset B để chứng minh lưu bền, và mở file CSV sau khi tải. Kiểm tra phần Manual/Auto/RPC vẫn chạy sau nạp. Các test journal trên laptop mô phỏng định dạng/ảnh bị hỏng, không thay thế thử cắt nguồn flash thật.

## Giới hạn thiết kế

- Nhật ký giữ 64 sự kiện gần nhất; có thể bỏ nhóm chưa kịp ghi nếu cắt nguồn đột ngột. Queue đầy được báo qua dropped trên web.
- Hai file luân phiên và CRC giúp phục hồi bản còn hợp lệ; không cam kết không mất dữ liệu trong mọi lỗi flash/filesystem.
- Không có giờ NTP thì lưu bootId+uptime thật; không suy đoán giờ lịch của dòng cũ.
- Web và đầu ra GPIO không đo được tốc độ quay thực tế. Phải quan sát quạt khi demo.
- N06 dùng ngưỡng >=32 / <=30 khác Rule Chain CoreIOT cũ (>32 / <=31).
- Chỉ được coi hoàn thành trên kit và yêu cầu chấm N06 sau khi nhóm có bằng chứng hoạt động thực tế.
