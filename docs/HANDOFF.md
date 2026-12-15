# Bàn giao buổi nạp khi người chuẩn bị code không có mặt

## Chia việc ngay tại bàn

| Người | Làm theo thứ tự | Bàn giao lại |
|---|---|---|
| Bạn A | Cấu hình A, test27.5, DHT20/LCD, lấy MAC A | Log đo, ảnh Device A, MAC A |
| Bạn B | Fan test, lấy MAC B, Manual RPC/web, ghép Auto | Log quạt/RPC/radio, ảnh quạt/cổng |
| Bạn quản lý CoreIOT, có thể làm từ xa | Token đúng Device, dashboard, RuleChain/notifications, packageOTA | Ảnh cấu hình, alarm/thông báo, versionOTA |

Một người có thể phụ chọn Port/nạp cho người kia. Không đổi đồng thời platform/thư viện/ngưỡng/cổng khi chưa có lỗi cụ thể.

## Trước buổi nạp

- Gửi nguyên gói mới, không chỉ gửi main.cpp.
- Hai máy mở đúng project, Build trước để tải toolchain và thư viện khi còn Internet ổn.
- Chuẩn bị hai token riêng và mạng2.4 tại chỗ.
- Thống nhất quạt D7–D8; không tự chọn cổng khác mà quên đổi hai GPIO.
- Giữ file secrets trên máy nạp, không để vào repo công khai.

## Trong buổi nạp

1. B thử quạt riêng, A thử số giả.
2. Ghi MAC A/B; điền lại peerMAC rồi nạp cả hai.
3. A thử cảm biến thật; B thử Manual và web.
4. Ghép Auto bằng sequence; thử mất mẫu.
5. CoreIOT thử alarm/thông báo.
6. Nếu còn thời gian và có quyền server, thử OTA.
7. Modbus chỉ làm khi đủ linh kiện/datasheet.
8. Kết thúc để A yolo_uno, B yolo_uno hoặc bản OTA đã xác nhận, không để test sequence/fan_test làm bản demo mặc định.

## Không cần chờ người ở nhà cho các thay đổi này

- Sửa SSID/password/token đúng Device.
- Điền MAC Station từ log.
- Chọn lại đúng Port.
- Sửa GPIO nếu chủ động đổi cổng, tra đúng bảng dây.
- Bật/tắt LCD hoặc chọn environment nguồn test/thật.

Sau thay đổi nhớ Build/Upload. Thay file cấu hình trên laptop không đổi firmware đang chạy.

## Khi gặp lỗi

Dừng ở chặng lỗi; gửi log theo TROUBLESHOOTING.md và ghi điều gì vừa thay. Chưa chạy qua fan_test thì chưa sửa RPC để tìm lỗi quạt; Device chưa có telemetry thì chưa sửa widget.

## Minh chứng tối thiểu nên lưu

- A source thật: Serial/LCD/CoreIOT cùng số.
- Manual: dashboard ON/OFF, fanOn và quạt.
- ESP-NOW/Auto: log seq A/B và dãy quạt.
- Mất mẫu: lúc đangON, ngừngA, B OFF sau15s.
- Web: IP LAN, lệnh và quạt trong cùng lượt.
- T12/T13: chain, alarm create/clear và thông báo thật.
- OTA: version1.0.0, gán gói, log tải/reboot, version1.1.0 và điều khiển lại.
- T02 nếu có: model/register, raw/°C, một lỗi/một phục hồi.

Kết quả chưa làm để trống trong checklist. Không lấy native test hoặc video số giả làm bằng chứng phần cứng thật.
