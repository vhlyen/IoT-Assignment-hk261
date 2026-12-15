# Checklist buổi thử kit và CoreIOT

Các ô dưới đây cố ý để trống: chỉ đánh dấu sau khi nhóm thực hiện thật. Source/build đã kiểm tra ở TEST_RESULTS.md, không phải kết quả kit.

Thông tin buổi thử:
- Ngày/giờ: …
- Người thử A/B/CoreIOT: …
- Revision board/cổng USB: …
- Mạng/channel: …
- Cổng quạt, chiều quay: …
- Firmware A/B: …
- Link thư mục minh chứng: …

| ID | Thử theo thứ tự | Kỳ vọng | Đạt? | Minh chứng/ghi chú |
|---|---|---|---|---|
| P01 | B fan_test, chưa nối mạng | OFF/ON3 lượt, cuốiOFF | | |
| P02 | Reset B normal | Manual/OFF | | |
| A01 | A test27.5 | CoreIOT27.5, source=test, timestamp mới | | |
| A02 | A DHT20 thật | Serial/LCD/CoreIOT khớp lượt đo | | |
| A03 | A chưa có cảm biến | sensorValid=false, không gửi0 giả | | |
| B01 | Dashboard setFan true/false Manual | Quạt/log/fanOn đúng | | |
| B02 | setFan kiểu sai như chuỗi "true" | Từ chối, không áp lệnh sai | | |
| B03 | Web ON, dashboard OFF | Web đọc lạiOFF | | |
| E01 | Auto dãy29→33→31→29 | OFF→ON→ON→OFF, seqA/B khớp | | |
| E02 | Auto thử lệnh tay | error auto_mode | | |
| E03 | A dừng lúc quạtON | 15 giây thiếu mẫu mới ->OFF | | |
| E04 | Reset A, vẫn để B Auto | BootId mới được nhận, tiếp tụcAuto | | |
| E05 | ChuyểnAuto vềManual | OFF rồi chờ lệnh tay | | |
| N01 | Ngắtserver, giữAP | WebManual vẫn điều khiển | | |
| N02 | Server hồi phục | B đăng kýRPC lại và gửi trạng thái | | |
| C01 | A lên33 trong sequence | HIGH_TEMPERATURE mới | | |
| C02 | A về31 | Alarm clear | | |
| C03 | Lên33 lần nữa | Alarm mới, thông báo mới đúng người nhận | | |
| O01 | OTA1.0.0→1.1.0 qua package | Tải/verify/boot mới, ON/OFF lại | | |
| O02 | Ngắt mạng lúc tải | Có lỗi/phục hồi đúng, không boot ảnh dở | | |
| M01 | Modbus nếu có | Raw/°C đúng, server và B cùng số | | |
| M02 | Modbus không phản hồi rồi phục hồi | Có lỗi, không dùng buffer cũ, đọc lại được | | |

## Ghi số liệu thực nghiệm

Không trừ trực tiếp millis A với giờ server để tính độ trễ: đó là hai đồng hồ khác gốc. Có thể quay video trong cùng lượt để đo thời gian từ thao tác đến phản ứng.

| Luồng | Lần đo | Bắt đầu | Kết thúc | Độ trễ | Điều kiện |
|---|---|---|---|---|---|
| Dashboard→quạt | | | | | |
| A→widget | | | | | |
| Alarm→thông báo | | | | | |
| GánOTA→version mới | | | | | |

Có file TEST_RESULTS_TEMPLATE.csv cùng thư mục để nhập thêm lượt đo. Chưa thử không điền số dự kiến vào bảng. Ghi lý do nếu thiếu quyền OTA, thiếu kênh thông báo hoặc chưa có cảm biến Modbus.
