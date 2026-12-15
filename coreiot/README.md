# Hướng dẫn người quản lý CoreIOT

Phần firmware đã có sẵn ở A/B. T12/T13 và dashboard phải được cấu hình trên tài khoản có quyền của lớp; không thể hoàn thành chỉ bằng việc nạp board.

Không cần tạo lại tenant hoặc kéo hai email sinh viên sang workspace mới để board gửi dữ liệu. Nhóm tiếp tục dùng hai Device Room Sensor A / Fan Control B trong workspace đang quản lý dashboard. Người nạp chỉ cần token đúng Device.

## 1. Device và token

1. Mở Devices, kiểm tra Room Sensor A và Fan Control B đã tồn tại.
2. Room Sensor A > Device credentials/Manage credentials.
3. Chọn kiểu Access token. Copy token đã Save và gửi riêng cho người A.
4. Fan Control B làm tương tự, gửi token B cho người B.
5. Không đổi sang MQTT Basic nếu đang dùng firmware này. Không tạo lại token chỉ để copy.
6. Khi cần thay token, phải Save trên server rồi điền/nạp lại board tương ứng.
7. Firmware mặc định dùng app.coreiot.io:1883. Nếu endpoint lớp khác, đổi MqttHost/MqttPort ở cả A/B.

Token không phải link dashboard, không phải tài khoản người dùng. Dashboard có quyền truy cập riêng. Một token dùng đúng Device; hai board dùng hai token khác nhau.

## 2. Kiểm tra dữ liệu trước khi dựng widget

A chạy yolo_uno_test:
- Devices > Room Sensor A > Latest telemetry.
- temperature=27.5, sensorValid=true, sampleSource=test.
- Timestamp mới khoảng 5 giây/lần.

B chạy yolo_uno:
- Fan Control B > Latest telemetry.
- fanOn=false, mode=manual, firmwareVersion=1.0.0.
- outputConfigured=true với cổng D7–D8 mặc định.
- Thời gian cập nhật tiếp tục tăng.

Chưa thấy telemetry thì tìm lỗi firmware/mạng/token trước. Thêm widget không tự tạo dữ liệu cảm biến.

## 3. Dashboard đang có BTL_IoT_261

1. Mở dashboard và bấm bút chì để chỉnh sửa.
2. Mở Entity aliases/Datasources. Tạo/chọn Room_A trỏ đúng Room Sensor A và Fan_B trỏ Fan Control B.
3. Widget Temperature: datasource Room_A, data key kiểu timeseries/latest value, key temperature, đơn vị °C.
4. Widget Humidity nếu cần: Room_A, key humidity, đơn vị %.
5. Thêm biểu đồ lịch sử temperature của A, cửa sổ thời gian phù hợp.
6. Thêm thẻ sensorValid và sampleSource để biết đang dùng dữ liệu thật hay test.
7. Thêm thẻ trạng thái fanOn, mode, firmwareVersion của Fan_B.
8. Apply và Save dashboard.

Tên tab có thể khác nhẹ theo bản CoreIOT. Nếu không có key trong gợi ý, xác nhận Device đã nhận ít nhất một mẫu rồi nhập đúng key.

Nếu T11 được xin điểm theo yêu cầu dùng template, nhóm cần dùng template được lớp cấp/hỗ trợ và ghi tên template cùng phần đã chỉnh sửa vào report. Gói source này không tự cài template vào server. Widget mới tự thêm không phải bằng chứng rằng template đã được dùng.

## 4. Hai nút Manual ON/OFF

1. Add widget > nhóm Control/RPC > chọn nút lệnh phù hợp.
2. Target entity/alias là Fan_B, không phải Room_A.
3. Nút Bật: method setFan, params boolean true.
4. Nút Tắt: method setFan, params boolean false.
5. Nếu widget yêu cầu hàm tính params, hàm cần trả true hoặc false, không trả chuỗi.
6. Chọn RPC một chiều nếu đang làm bản cơ bản; chọn hai chiều khi cần đọc phản hồi ok/error.
7. Apply/Save, đảm bảo B đang Manual.
8. Bấm Bật rồi Tắt. So quạt, Serial và fanOn.
9. Với switch yêu cầu method đọc: getFan trả boolean; method ghi setFan nhận boolean.
10. Không dùng riêng hình nút vừa bấm làm bằng chứng quạt chạy; phải xem fanOn mới và quạt thực tế.

Ví dụ nội dung RPC:

    {"method":"setFan","params":true}

Trong Auto, setFan bị từ chối. Dùng mục tiếp theo để đổi mode.

## 5. Hai nút chọn chế độ

- Nút Manual: method setMode, params là chuỗi manual.
- Nút Auto: method setMode, params là chuỗi auto.
- getMode trả chuỗi hiện tại; getState trả object nếu cần dùng widget tùy chỉnh.

JSON ví dụ:

    {"method":"setMode","params":"auto"}

Không gửi params={"mode":"auto"} qua RPC. Object đó chỉ dùng cho HTTP POST /api/mode của web B.

Khi chọn Manual từ Auto, quạt OFF rồi chờ lệnh. B boot/reset cũng mặc định Manual/OFF. Ở Auto, widget tay có thể vẫn cho bấm nhưng firmware từ chối và trả error auto_mode.

## 6. T12 — RuleChain tạo và xóa alarm

### 6.1 Chuẩn bị đúng nhánh

1. Mở Rule chains/Rule engine.
2. Xác định chain đang nhận dữ liệu Device A từ Device Profile.
3. Export/ghi lại chain hiện tại trước khi chỉnh, để người quản lý tự phục hồi khi nối sai.
4. Giữ đường lưu time series (Save timeseries) đang có. Không thay nó bằng một nhánh chỉ tạo alarm.
5. Thêm nhánh xử lý bản tin telemetry, lọc originator chỉ là Room Sensor A.
6. Có thể dùng Script Filter với scripts/01_device_a.js nếu metadata.deviceName có giá trị. Dùng Debug xem metadata; thiếu trường này thì chọn node lọc originator theo Device, không bỏ luôn bước lọc nguồn.
7. Chọn ngôn ngữ JavaScript cho các script dưới đây nếu node có lựa chọn JavaScript/TBEL. Không dán bản JavaScript vào ô TBEL. Nối tiếp một Script Filter kiểm tra mẫu bằng scripts/02_valid_temperature.js.
8. Chỉ nhánh True của cả lọc nguồn và lọc hợp lệ mới đi vào so ngưỡng.

Các node có thể mang tên khác theo phiên bản, nhưng quan hệ xử lý là:

    Telemetry → lưu dữ liệu như cũ
              → đúng Device A → mẫu hợp lệ → nhánh tạo alarm
                                            → nhánh xóa alarm

Đây là hai nhánh song song từ mẫu hợp lệ, không phải yêu cầu điều kiện tạo True rồi mới được đi xóa.

### 6.2 Nhánh tạo alarm

1. Thêm Script Filter dùng scripts/03_create_alarm.js: temperature > 32.
2. Nhánh True nối Create Alarm.
3. Alarm type đặt HIGH_TEMPERATURE, severity chọn mức phù hợp demo, ví dụ MAJOR.
4. Nếu node yêu cầu details script, dùng scripts/05_alarm_details.js.
5. Chọn tạo ngay theo bản tin, không thêm delay không có trong spec.
6. Với cùng alarm type/originator đang tồn tại, lần nhiệt độ cao tiếp theo nên giữ/cập nhật alarm hiện hữu.
7. Lưu chain và xác nhận alarm của đúng Device A.

### 6.3 Nhánh xóa alarm

1. Từ mẫu hợp lệ tạo một Script Filter khác dùng scripts/04_clear_alarm.js.
2. Nhánh True nối Clear Alarm, cùng type HIGH_TEMPERATURE và cùng originator A.
3. Mẫu <=31 xóa alarm đang mở.
4. Mẫu trong khoảng (31,32] không tạo/xóa, để giữ trạng thái trước.
5. Lưu chain.

Không tạo alarm từ bản tin fanOn của B. Không dùng temperature cũ khi A gửi sensorValid=false.

## 7. T13 — Gửi thông báo khi alarm mới được tạo

Cách cấu hình tùy quyền/kênh trên instance lớp:

- Nếu có Notifications/Notification center: tạo rule nguồn Alarm, lọc type HIGH_TEMPERATURE, event Created; chọn người nhận và kênh Web hoặc email được hỗ trợ.
- Nếu lớp dùng node Send notification/Send email trong RuleChain: nối từ quan hệ Created của node Create Alarm. Không nối cả Updated vào gửi thông báo cho mỗi mẫu nóng.
- Kênh email cần cấu hình mail server/quyền thật. Nếu chưa có, dùng kênh Web được cấp và ghi đúng loại thông báo trong report.

Nội dung gợi ý: “Phòng vượt ngưỡng nhiệt độ. Mở dashboard để kiểm tra.” Có thể thêm dữ liệu alarm details theo template của server.

Không cần nhập mật khẩu email cá nhân vào code A/B. Không có thông báo thật thì chưa nghiệm thu T13, dù node tạo alarm đã chạy.

## 8. Test có thứ tự, không cần làm nóng cảm biến

1. A nạp yolo_uno_sequence. Đợi A gửi 29.
2. 29: chưa có alarm mới.
3. 33: tạo HIGH_TEMPERATURE; người nhận thấy một thông báo mới.
4. 31: clear alarm.
5. 29: giữ không có alarm mở.
6. Chu kỳ tiếp theo tới 33: tạo alarm mới và một thông báo mới.
7. Chụp chain, điều kiện, alarm history và thông báo có giờ nhận.
8. Nạp A yolo_uno để trở về dữ liệu thật sau khi quay.

Muốn thử bản tin sai/độ bền filter trên máy tính: node tools/check_coreiot.js ở thư mục ngoài cùng. Kết quả đó chỉ xác nhận script, không thay cho test node/alarm/server thật.

## 9. T14 — Gán firmware B

Làm theo Board_B_PlatformIO/docs/OTA_CoreIOT.md. Nhắc lại các giá trị phải khớp:

| Mục | Giá trị |
|---|---|
| Device nhận | Fan Control B |
| Title | BTL_Fan_B |
| Version mới | 1.1.0 |
| Checksum | SHA256 |
| File | .pio/build/yolo_uno_ota_v110/firmware.bin |
| Bản đang chạy trước demo | yolo_uno 1.0.0 qua USB |
| Bản mới | Chỉ Build, phân phối qua gói server |

Không nạp bootloader/partition/ảnh gộp vào ô firmware ứng dụng. Nếu menu/quyền/API OTA không có trên server lớp, hỏi quản trị về endpoint và quyền; firmware không tự tạo được chức năng server.

## 10. Phân biệt thông tin để report

- Dashboard nhận dữ liệu, điều khiển và template: bằng chứng cho phần T11 tương ứng đã làm.
- Node tạo/xóa alarm đúng: bằng chứng T12.
- Người nhận thật sự thấy thông báo: bằng chứng T13.
- Firmware tải qua mạng rồi boot phiên bản mới: bằng chứng T14.
- Không dùng dòng “Build SUCCESS” thay cho bất kỳ bằng chứng server/phần cứng nào.
