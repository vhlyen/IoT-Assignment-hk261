# Nối dây và cổng mặc định

## Hai board phải là YoloUNO ESP32-S3

Ảnh hộp AIoT kit có thể ghi Yolo:Bit, nhưng nhóm đang dùng **hai YoloUNO**. Module quạt/cảm biến lấy từ kit có thể dùng theo cổng tương ứng; firmware ESP32-S3 trong gói này không nạp cho Yolo:Bit.

## A — cảm biến và LCD

| Module | Cổng cắm | GPIO/giao tiếp |
|---|---|---|
| DHT20 | I2C1 | SDA11, SCL12, địa chỉ 0x38 |
| LCD 16x2 I2C kèm backpack | I2C2 | Cùng SDA11/SCL12, thư viện tự tìm backpack hỗ trợ |
| USB | Cổng nạp A | Nguồn + truyền dữ liệu |

I2C1/I2C2 là hai jack cùng bus, không phải hai bus phần mềm khác nhau. Không cắm cảm biến I2C vào D7–D8 chỉ vì hình dạng jack giống nhau. A không còn cần module nút nhấn đôi.

Nếu LCD không nhận, để firmware báo lỗi và kiểm tra cáp/backpack; chưa cần đổi thư viện đang ghim. Có thể đặt LcdEnabled=false để chạy riêng phần đo/gửi.

## B — quạt mini OhStem có mạch, hai tín hiệu

| Thành phần | Kết nối chọn cho gói bàn giao |
|---|---|
| Cáp Grove module quạt | Cổng D7–D8 trên B |
| S1 | D7 / GPIO10 |
| S2 | D8 / GPIO17 |
| Nguồn/GND module | Qua đúng cáp/cổng module theo tài liệu hãng |
| USB B | Nguồn và truyền dữ liệu, độc lập cáp A |

Hãng mô tả module có GND, VCC, S2 (nghịch), S1 (thuận). Đừng tháo động cơ trần khỏi module rồi nối vào GPIO. Dùng nguồn đúng bộ kit và kiểm tra tài liệu revision; không tự cấp 5/12 V vào chân tín hiệu.

Ánh xạ của firmware:

| Trạng thái | S1 | S2 |
|---|---|---|
| OFF | LOW | LOW |
| ON thuận | HIGH | LOW |
| ON khi FanReverse=true | LOW | HIGH |

Code hạ cả hai LOW trước khi đặt trạng thái mới. Không dùng HIGH/HIGH để ra lệnh bật. Project chỉ cần một chiều quạt; không có PWM tốc độ.

Nếu chọn cổng khác, phải đổi **cả hai GPIO**, không chỉ đổi tên D7 trong README:

| Cổng | Chân thứ nhất | Chân thứ hai |
|---|---|---|
| D3–D4 | GPIO6 | GPIO7 |
| D5–D6 | GPIO8 | GPIO9 |
| D7–D8, mặc định | GPIO10 | GPIO17 |
| D9–D10 | GPIO18 | GPIO21 |

Bảng dựa trên pins_arduino.h của OhStem YoloUNO, link trong REFERENCES.md. Đối chiếu nhãn/revision board thật trước khi nạp.

Firmware chặn GPIO USB19/20 và vùng flash/PSRAM26..37 trong cấu hình đầu ra. Đây chỉ là kiểm tra phần mềm, không thay thế pinout hoặc việc kiểm tra đã cắm đúng cổng.

## Trước khi nạp thử

1. Ngắt nguồn khi đổi dây.
2. Cánh quạt không vướng đồ/vỏ hộp.
3. Cắm chắc cáp module và USB truyền dữ liệu.
4. Nạp yolo_uno_fan_test của B; chưa cần Wi-Fi/token.
5. Nếu reset khi quạt bật, kiểm tra nguồn/cáp trước khi đổ lỗi MQTT.
6. Sau test, nạp lại yolo_uno để chạy hệ thống thật.

## Một máy tính và hai kit

Có thể làm nếu có hai cổng/cáp. Dùng pio device list rồi ghi rõ cổng nào là A/B. Cách ít nhầm nhất: cắm từng board để nạp/copy Station MAC, sau đó cắm cả hai để ghép. Khi cả hai đang cắm, dùng --upload-port và --port tương ứng.

Dùng hai laptop cũng được. ESP-NOW cần cùng channel; web B cần thiết bị mở trình duyệt cùng LAN. Cáp USB không truyền dữ liệu cảm biến A→B trong thiết kế này.
