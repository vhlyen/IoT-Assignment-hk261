# Board B — cập nhật N06 phiên bản 1.2.0

**Bắt đầu tại [README_N06.md](README_N06.md)** để nạp, test và quay video N06. Chọn environment `yolo_uno_n06`, giữ file secrets từ source đang chạy và bỏ gán OTA 1.1.0 cũ trước khi nạp.

Các phần dưới là tài liệu chức năng gốc; tên environment/version trong đó có thể là 1.0.0/1.1.0. Khi demo N06, luôn dùng `yolo_uno_n06`.

---

# Board B — quạt mini hai tín hiệu, CoreIOT, Auto, web và OTA

Bản bàn giao 09/12/2026. Mặc định firmware 1.0.0, bản demo OTA 1.1.0. Đọc README.md ở thư mục ngoài cùng BTL_IoT_261_Full để làm đủ các chặng.

## Phần cứng đã chọn

Module quạt mini OhStem có S1/S2, cắm cổng D7–D8 trên YoloUNO ESP32-S3:
- S1=GPIO10.
- S2=GPIO17.
- OFF: LOW/LOW.
- ON thuận: HIGH/LOW.
- FanReverse=true: LOW/HIGH.

Đây là module có mạch kèm động cơ, không phải động cơ trần nối vào GPIO. Pinout chính thức và hướng dẫn quạt trong docs/REFERENCES.md của gói chung.

Bản này thay thế kiểu FanGpio một chân của gói B trước. Không chỉ đổi FanGpio ở bản cũ rồi coi là đã cấu hình đúng hai tín hiệu.

## Thử ngay khi chưa có Wi-Fi

1. Cắm module vào D7–D8.
2. Mở project B trong VS Code.
3. Chọn yolo_uno_fan_test, Build/Upload/Monitor 115200.
4. RESET: quạt OFF/ON ba lượt, mỗi mức 2 giây; cuối cùng OFF.
5. Copy Station MAC B trên log để người A điền.
6. Test xong nạp yolo_uno để chạy IoT.

## Cấu hình riêng

Copy include/board_b_secrets.example.h thành board_b_secrets.h:
- WIFI_NAME/WIFI_PASSWORD: mạng 2.4 GHz nơi board chạy.
- COREIOT_TOKEN: Device Fan Control B.
- BOARD_B_PEER_MAC: Station MAC A.
- BOARD_B_FAN_S1/S2 giữ 10/17 khi dùng D7–D8.

Không cần tạo MQTT riêng; firmware dùng broker lớp, mặc định app.coreiot.io:1883. Thiếu MAC A vẫn chạy Manual/MQTT/web, Auto chưa có mẫu thì OFF.

## Environment

| Environment | Dùng khi nào |
|---|---|
| yolo_uno | Hệ thống quạt thật, bản 1.0.0 |
| yolo_uno_fan_test | Chỉ thử module quạt tại bàn, cuối cùng OFF |
| yolo_uno_led_test | LED ngoài GPIO10 qua điện trở, một chân; tháo module quạt ra |
| yolo_uno_ota_v110 | Build file ứng dụng 1.1.0 để gán OTA, không Upload USB khi quay OTA |

Khi dùng nguồn quạt thật trong buổi ghép, chọn yolo_uno, không để board ở fan_test hoặc led_test.

## Chức năng

- Boot Manual/OFF, không khôi phục ON từ lần trước.
- RPC setFan boolean, setMode chuỗi manual/auto.
- getFan/getMode/getState phục vụ widget đọc trạng thái.
- ESP-NOW chỉ nhận MAC A, kiểm tra packet và seq/bootId.
- Auto >=32°C ON, <=30°C OFF, ở giữa giữ nguyên.
- Mẫu lỗi hoặc thiếu mẫu mới đủ 15 giây -> Auto OFF.
- Manual từ chối để số đo tự ghi đè lệnh tay; Auto từ chối setFan từ web/dashboard.
- Web LAN tại IP B, HTML/JS nhúng trong firmware.
- MQTT reconnect và gửi lại trạng thái mới nhất.
- OTA MQTT kiểm tra SHA256, title/version, size và ảnh chương trình; Manual/OFF lúc cập nhật.

fanOn là lệnh đầu ra driver, không đo tốc độ/cánh quạt. T12/T13 cấu hình trên CoreIOT, B không tự tạo alarm hoặc gửi email.

## Mở web và dùng RPC

Sau khi có Wi-Fi, Serial in http://<IP_B>/. Laptop/điện thoại mở trang phải cùng LAN.

HTTP:
- GET /api/state: trạng thái.
- POST /api/fan: {"on":true} hoặc {"on":false}.
- POST /api/mode: {"mode":"manual"} hoặc {"mode":"auto"}.
- POST dùng Content-Type application/json.

RPC:
- {"method":"setFan","params":true}
- {"method":"setMode","params":"auto"}

RPC setMode dùng chuỗi, không gửi object của HTTP. Lệnh bị từ chối trả lỗi auto_mode/updating; trạng thái thực tế tiếp tục do B quyết định. Khi về Manual, OFF rồi chờ lệnh mới.

## Các file để hiểu code

- src/main.cpp: setup/task và self-test.
- include/fan_policy.h: quy tắc thuần, không phụ thuộc GPIO/mạng.
- include/fan_output.h: ánh xạ ON/OFF sang S1/S2.
- src/fan_control.cpp: mutex và ghi GPIO.
- src/espnow_receiver.cpp: callback chỉ copy queue, task giải mã/xử lý.
- src/coreiot_client.cpp: MQTT/RPC, topic và telemetry.
- src/web_server.cpp: trang web, JavaScript và HTTP API.
- src/mqtt_ota.cpp: máy trạng thái OTA và xử lý lỗi.
- tools/check_logic.cpp: kiểm tra logic không cần kit.

Không ghi GPIO vào callback web/MQTT riêng. Mọi nguồn lệnh gọi chung commandFan/commandMode.

## OTA

Đọc docs/OTA_CoreIOT.md. B đang 1.0.0; Build yolo_uno_ota_v110; lấy .pio/build/yolo_uno_ota_v110/firmware.bin; package title BTL_Fan_B, version 1.1.0, checksum SHA256. Giữ nguyên pin/config/partition của hai bản.

B có client OTA tương thích ThingsBoard; cần quyền/package/API tương ứng trên CoreIOT lớp. Chưa có kit/server thật trong lượt tạo gói, không ghi T14 hoàn thành chỉ từ Build SUCCESS.
