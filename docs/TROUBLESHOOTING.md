# Tìm lỗi theo chặng, không sửa nhiều thứ cùng lúc

Luôn ghi environment, tên board A/B, Port và dòng log trước khi sửa. Mỗi lần chỉ đổi một nhóm nguyên nhân rồi Build/Upload lại.

| Hiện tượng | Kiểm tra theo thứ tự |
|---|---|
| Không có cổng Serial | Cáp dữ liệu, USB, chọn đúng board/cổng; đóng app đang giữ cổng |
| Upload không vào bootloader | Đóng Monitor; BOOT + RESET; chọn đúng cổng mới xuất hiện |
| Upload SUCCESS nhưng không có log | Monitor 115200, bấm RESET, đúng cổng, cáp USB |
| A không có IP | SSID/password, 2.4 GHz, sóng, mạng có yêu cầu web login không |
| MQTT state -2 | Board đã có IP chưa, host app.coreiot.io/port1883 đúng chưa, đường tới server |
| MQTT state 4/5 | Access token đúng Device, đã Save, firmware dùng token mới nhất, không phải MQTT Basic |
| Người nạp không thấy Device trên tài khoản riêng | Device ở workspace quản lý của nhóm; board vẫn gửi được bằng token đúng, không cần tạo Device trùng |
| Published nhưng Device trống | Đúng server, đúng Device/token; publish QoS0 chưa phải ACK ứng dụng server |
| Latest telemetry có số mà widget N/A | Alias/datasource, key temperature, time window, Save dashboard |
| A luôn 27.5 | Đang yolo_uno_test; nạp yolo_uno để dùng DHT20 thật |
| A chạy dãy nhưng người dùng tưởng cảm biến dao động | source=test; nạp lại nguồn thật sau quay |
| DHT20 lỗi/valid=0 | Cắm đúng I2C, nguồn/cáp, SDA11/SCL12, đúng loại DHT20 |
| LCD lỗi nhưng DHT20/MQTT chạy | Kiểm tra LCD/backpack/cáp; để LcdEnabled=false nếu chưa dùng LCD |
| Quạt không quay ở fan_test | Cổng D7–D8, có nguyên module mạch, cáp Grove, nguồn; chưa xét MQTT |
| Quạt quay ngược chiều mong muốn | Đổi FanReverse=true, Build/Upload; giữ cả hai đầu vào được điều khiển |
| Quạt luôn chạy theo chu kỳ | B còn yolo_uno_fan_test; nạp lại yolo_uno |
| Quạt chạy bất thường với test LED | Tháo quạt; LED mode chỉ dùng một chân. Nạp đúng mode quạt hai chân |
| outputConfigured=false | S1/S2 hợp lệ, khác nhau, không dùng USB/flash/PSRAM; MAC không quyết định GPIO |
| Dashboard bấm mà không đổi | Target Fan Control B, method setFan, boolean params, B online, mode manual |
| Nhận auto_mode | B đang Auto; chọn Manual trước. Đây là từ chối đúng thiết kế |
| B reset rồi Auto không tiếp tục | Boot về Manual/OFF; chọn Auto lại sau boot |
| Web không mở | IP B mới nhất, cùng LAN, dùng http://, router có cô lập client không |
| Web đổi nhưng dashboard giữ số cũ | MQTT có kết nối chưa, xem timestamp fanOn; widget phải đọc telemetry B |
| Web bị giữ như đơ khi MQTT mất | Source mới có task riêng. Kiểm tra đã nạp đúng gói/đúng env, log Wi-Fi và nguồn |
| ESP-NOW không sẵn sàng | secrets có MAC peer thật; đã nạp lại; MAC Station chứ không router/IP |
| A MAC_ACK nhưng B không nhận | MAC nguồn A trong B, header24 byte/version1 giống nhau, log ESP-NOW B |
| ESP-NOW chập chờn khi nối Wi-Fi | Cùng channel thật; mesh/AP khác channel; thử cùng hotspot2.4 |
| Auto bật rồi OFF sau15s | Mẫu đã quá hạn; tìm đường A gửi/B nhận, nguồn A và seq mới |
| Gói trùng nhưng không kéo dài quạt ON | Đúng thiết kế; retry không được giả làm mẫu mới |
| Có alarm mà chưa có thông báo | Rule Created, người nhận/kênh/quyền, notification rule/type đúng |
| Cảnh báo không clear ở31 | Nhánh clear phải nối song song từ mẫu hợp lệ, cùng originator và alarm type |
| OTA không bắt đầu | B yolo_uno, online, package gán Device B, title/version/size/SHA256, quyền/API lớp |
| OTA báo title/checksum | Title BTL_Fan_B, SHA256, đúng .bin ứng dụng; không sửa checksum cho khớp file sai |
| OTA xong vẫn version cũ | Xem log boot/khe app, build env v110 thật, không lấy firmware.bin của env khác |
| OTA version mismatch bị chặn | Build lại đúng version, tạo/gán package có checksum mới, đừng flash lặp ảnh sai |
| Modbus luôn invalid | Chưa có UART/register/scale hoặc sai datasheet; DHT20 không phải cảm biến RS485 |

## Ba log cần gửi khi nhờ người ở nhà xem

1. 10–20 dòng sau RESET có firmware/source, Station MAC, IP/channel.
2. 10–20 dòng lúc thao tác lỗi, có lệnh và phản ứng.
3. Ảnh Latest telemetry đúng Device, gồm timestamp và key liên quan.

Ghi kèm tên environment vừa nạp và cổng cắm quạt. Không cần gửi token/mật khẩu trong log; firmware không in chúng.

## Khi board reset lúc bật quạt

Kiểm tra cáp/nguồn/module trước, lưu reset reason trên Serial nếu có. Không tăng stack hoặc đổi Wi-Fi ngẫu nhiên để che một lỗi nguồn. Ngắt nguồn để kiểm tra dây rồi thử lại fan_test riêng.
