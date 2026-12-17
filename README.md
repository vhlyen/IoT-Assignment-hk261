# BTL IoT 261 — Bộ source và hướng dẫn nạp

Đề tài: **Giám sát nhiệt độ phòng và điều khiển quạt qua CoreIOT**, hai YoloUNO ESP32.

Nhóm thực hiện lần lượt từ chặng 0; mỗi chặng đạt rồi mới sang chặng tiếp. Mã nguồn có comment tiếng Việt ở đầu file, trước các hàm và tại các nhánh xử lý quan trọng.

## Đọc trước

1. Mở **Board_A_PlatformIO** hoặc **Board_B_PlatformIO** trong VS Code, không mở nhầm thư mục ngoài cùng rồi tìm nút Upload.
2. Điền Wi-Fi nơi đặt board và token đúng Device. A dùng Room Sensor A; B dùng Fan Control B.
3. Quạt mini trong AIoT kit được chọn cắm **D7–D8 trên B**. Cấu hình mặc định S1=GPIO10, S2=GPIO17.
4. Chưa cần A hoặc CoreIOT vẫn test được quạt bằng environment **yolo_uno_fan_test**.
5. **Build thành công chưa phải đã nghiệm thu feature.** Xem TEST_RESULTS.md và đánh dấu kết quả kit trong docs/TEST_CHECKLIST.md sau khi thực sự thử.

## Đề tài và luồng hệ thống

- A: đọc DHT20, hiện LCD, gửi temperature lên CoreIOT và gửi gói trực tiếp sang B bằng ESP-NOW.
- B: điều khiển quạt, nhận RPC dashboard, nhận nhiệt độ A để chạy Auto, phục vụ web LAN và nhận firmware OTA.
- CoreIOT: lưu dữ liệu, dashboard, RuleChain tạo/xóa alarm và gửi thông báo.
- Cả hai board kết nối trực tiếp server bằng hai Device riêng. ESP-NOW là đường cục bộ bổ sung, không biến B thành gateway.

Trong Mode Manual, người dùng quyết định ON/OFF. Trong Mode Auto, B quyết định theo số đo A: >=32°C bật, <=30°C tắt, khoảng giữa giữ trạng thái. Chuyển về Manual thì OFF rồi chờ lệnh mới. Auto thiếu mẫu mới trong 15 giây hoặc nhận mẫu lỗi thì OFF.

## Danh sách phần mềm đã triển khai

| Phần | Nằm ở đâu | Code | Cách xác nhận ở buổi nạp |
|---|---|---|---|
| DHT20 nhiệt độ/độ ẩm 5 giây | A | Đã viết | Chặng 3: Serial/LCD/Latest telemetry khớp |
| LCD 16x2 I2C | A | Đã viết, tiếp tục chạy khi thiếu LCD | Chặng 3 |
| Số giả 27.5°C | A environment test | Đã viết | Chặng 2 |
| Dãy 29→33→31→29 | A environment sequence | Đã viết, không cần sửa source | Chặng 5/6 |
| MQTT, thử nối lại | A/B | Đã viết | Chặng 2/4 và thử mất server |
| Quạt hai tín hiệu S1/S2 | B | Đã viết | Chặng 1: kiểm tra quạt thật |
| RPC setFan/setMode, fanOn/mode | B | Đã viết | Chặng 4 |
| T06 ESP-NOW A→B | A/B | Đã viết, chung header 24 byte | Chặng 5 |
| Auto, hysteresis, lọc gói trùng, timeout | B | Đã viết, có test logic | Chặng 5 |
| T07 web nội bộ | B | Đã viết, HTML/CSS/JS nhúng trong firmware | Chặng 4/7 |
| T12 RuleChain | coreiot/scripts + hướng dẫn | Đã viết script điều kiện | Phải cấu hình node và thử trên CoreIOT |
| T13 thông báo | Hướng dẫn CoreIOT | Phụ thuộc kênh/quyền trên instance lớp | Tạo alarm mới và thấy thông báo thật |
| T14 OTA MQTT + SHA256 | B | Đã viết client và hai bản version | Chặng 8, cần CoreIOT hỗ trợ API/package |
| T02 Modbus RTU RS485 | A environment modbus | Đã viết nhánh FC03/FC04 và chuyển đổi | Cần cảm biến/transceiver thật, datasheet |
| Bỏ hai nút/đầu ra A | A | Đã xóa khỏi code | A không cần nối GPIO8/9/10/17 cho nút |

Các mục “đã viết” là trạng thái source, không khẳng định đã quay demo hay chạy trên máy chủ của lớp. Kết quả kiểm tra tự động nằm trong TEST_RESULTS.md. Chưa có kit nối vào máy tạo gói này.

DHT20 là I2C; nó không thay thế phần cứng Modbus để xin T02. Quạt chỉ có ON/OFF trong project; chưa điều khiển tốc độ và chưa có cảm biến xác nhận cánh quạt đang quay.

## Cấu trúc giống cách làm lab

    BTL_IoT_261_Full/
      README.md                 Đọc theo thứ tự ở đây
      TEST_RESULTS.md           Kết quả build và test tự động
      Board_A_PlatformIO/
        platformio.ini
        include/                Header, cấu hình, dữ liệu dùng chung
        src/main.cpp            setup và tạo task
        src/temp_humi_monitor.cpp
        src/global.cpp
        src/coreiot_client.cpp
        src/espnow_sender.cpp
      Board_B_PlatformIO/
        platformio.ini
        include/fan_policy.h    Quy tắc Manual/Auto
        include/fan_output.h    Ánh xạ ON/OFF sang S1/S2
        src/main.cpp
        src/fan_control.cpp
        src/coreiot_client.cpp
        src/espnow_receiver.cpp
        src/web_server.cpp
        src/mqtt_ota.cpp
      coreiot/                  Hướng dẫn và script cho RuleChain
      docs/                     Nối dây, đọc code, checklist, tìm lỗi
      tools/configure_team.py   Nhập cấu hình cho cả A/B, không bắt buộc
      tools/run_checks.py       Chạy lại test và build, không upload

Dùng Arduino framework + FreeRTOS: setup tạo task, task có vòng lặp và vTaskDelay để nhường CPU. Web dùng WebServer như lab. Source không dựa vào các file riêng.

## Thông tin mỗi người cần chuẩn bị

| Giá trị | Lấy ở đâu | Dùng làm gì |
|---|---|---|
| Wi-Fi SSID/password | Mạng 2.4 GHz nơi kit hoạt động | Cho board vào mạng |
| MQTT host/port | Server lớp; mặc định app.coreiot.io:1883 | Địa chỉ server cho firmware |
| Access token A | Credentials của Room Sensor A | A gửi vào đúng Device A |
| Access token B | Credentials của Fan Control B | B nhận lệnh/gửi vào đúng Device B |
| Station MAC A/B | Serial sau boot | Ghép ESP-NOW |
| IP B | Serial sau khi B có Wi-Fi | Mở web trên B từ cùng LAN |

 Token không cấp quyền chỉnh sửa dashboard. Bạn nạp board không cần đăng nhập tài khoản CoreIOT của người quản lý để board gửi được dữ liệu.

Hai board ở trường có thể dùng hotspot 2.4 GHz hoặc mạng được cấp cho kit. Mạng yêu cầu đăng nhập qua trình duyệt cần cách cấp kết nối riêng; SSID/password trong firmware không tự vượt bước đăng nhập đó.

## Chặng 0 — Cài công cụ, nối dây và nhập cấu hình

### 0.1 Cài/mở project

1. Giải nén cả gói, giữ tên thư mục như trên.
2. Cài VS Code và extension PlatformIO IDE nếu chưa có.
3. File > Open Folder > chọn Board_B_PlatformIO để thử B trước.
4. Cắm cáp USB truyền dữ liệu. Đợi PlatformIO tải platform/thư viện lần đầu; việc này có thể lâu.
5. Dùng Project Tasks chọn environment, rồi Build/Upload/Monitor. Monitor là 115200.
6. Khi Upload báo không tìm thấy cổng, kiểm tra cáp/cổng, đóng Monitor; xem pio device list.
7. Nếu cần vào bootloader, giữ BOOT, nhấn/thả RESET, thả BOOT rồi thử Upload.

Bộ source ghim espressif32 6.12.0 / Arduino-ESP32 2.0.17. Không tự đổi platform lên bản mới trong buổi ghép; API callback ESP-NOW có thể đổi. Environment tên yolo_uno dùng cấu hình ESP32-S3-DevKitC-1 với số GPIO khai báo tường minh, 8 MB flash đầu và chưa bật PSRAM. Đây không phải target Yolo:Bit.

### 0.2 Nối phần cứng

Ngắt nguồn trước khi đổi dây. Xem docs/WIRING.md.

- A: DHT20 vào I2C1, LCD vào I2C2. Hai cổng dùng chung SDA11/SCL12.
- B: **nguyên module quạt mini có mạch**, nối cáp Grove vào cổng D7–D8.
- Không cắt dây lấy động cơ trần rồi nối vào GPIO.
- Hai board vẫn cần hai cáp/nguồn. Có thể dùng một laptop với hai cổng USB, nhưng chọn đúng Port mỗi lần.

### 0.3 Nhập Wi-Fi/token — chọn một trong hai cách

Cách nhập bằng file, đơn giản và không cần Python:

1. A: copy include/board_a_secrets.example.h thành include/board_a_secrets.h.
2. B: copy include/board_b_secrets.example.h thành include/board_b_secrets.h.
3. Điền ba dòng WIFI_NAME, WIFI_PASSWORD, COREIOT_TOKEN trong từng file.
4. Chưa biết MAC thì giữ các byte 0 để làm chặng MQTT/Manual trước.
5. Sau khi có MAC thật, điền BOARD_A_PEER_MAC = MAC B và BOARD_B_PEER_MAC = MAC A.
6. B ở D7–D8 thì giữ BOARD_B_FAN_S1=10, BOARD_B_FAN_S2=17.

Hoặc chạy từ thư mục ngoài cùng:

    python3 tools/configure_team.py

Tool hỏi Wi-Fi, token A/B và MAC A/B; token/mật khẩu không được in lại. Chưa có MAC có thể Enter bỏ qua. Sau chặng 1/2, chạy lại và điền MAC; Enter ở mục đã có để giữ cấu hình. Chạy kiểm tra file:

    python3 tools/configure_team.py --check

Tool chỉ kiểm tra có/thiếu giá trị trong file, không xác nhận mạng/server. Các file secrets bị loại khỏi Git. Giữ token kiểu **Access token** trên CoreIOT; không chuyển sang MQTT Basic hoặc nhấn tạo token mới trong lúc đang dùng token cũ trên board.

## Chặng 1 — Thử riêng quạt trên B, chưa cần A/CoreIOT

1. Cắm quạt vào D7–D8 trên B.
2. Trong PlatformIO chọn environment yolo_uno_fan_test.
3. Build, Upload, mở Monitor 115200, nhấn RESET.
4. Tìm log S1=10 S2=17 và outputConfigured=1.
5. Quạt OFF/ON ba lượt, mỗi mức 2 giây; cuối cùng phải dừng OFF.
6. Serial kết thúc bằng SELFTEST DONE. Chụp lại Station MAC của B.
7. Nếu quạt không quay, chưa đi tiếp phần MQTT: xem cáp/cổng/nguồn và bảng lỗi.
8. Khi test xong, **nạp lại yolo_uno** để B chạy hệ thống IoT.

Lệnh Terminal nếu dùng CLI, chạy bên trong Board_B_PlatformIO:

    pio run -e yolo_uno_fan_test
    pio run -e yolo_uno_fan_test -t upload
    pio device monitor -b 115200

Nếu chiều gió không đúng, đổi FanReverse=true trong include/board_config.h của B rồi Build/Upload lại. Quạt vẫn chỉ chạy một chiều đã chọn; project không tự đảo chiều khi đang quay.

Không cần dùng yolo_uno_led_test nếu đã có quạt. Environment LED chỉ dành cho LED NGOÀI qua điện trở ở GPIO10; không cắm module quạt khi chạy test LED một chân.

## Chặng 2 — A gửi số giả, xác nhận MQTT và dashboard

1. Mở Board_A_PlatformIO. Kiểm tra Wi-Fi và token Room Sensor A.
2. Chọn yolo_uno_test, Build/Upload/Monitor, nhấn RESET.
3. Serial cần có Station MAC, WIFI IP/channel, MQTT Da ket noi CoreIOT.
4. Sau đó có Published chứa temperature 27.50, sensorValid true, sampleSource test.
5. Người quản lý mở Devices > Room Sensor A > Latest telemetry.
6. Phải thấy temperature=27.5 và thời gian cập nhật khoảng 5 giây/lần.
7. Chụp Station MAC A, gửi cho người nạp B.
8. Trong dashboard, widget Temperature chọn đúng Device A và key temperature. Nếu Device đã có dữ liệu mà widget N/A, sửa datasource trước khi sửa firmware.

Bản test gửi dữ liệu giả có đánh dấu rõ. Không dùng kết quả này để khẳng định DHT20 thật đã chạy.

## Chặng 3 — A đọc cảm biến thật và LCD

1. DHT20/LCD nối như WIRING.md.
2. Chọn environment yolo_uno của A, Build và Upload.
3. Serial phải có source=dht20, valid=1, temperature và humidity.
4. LCD hiện cùng nguồn số đo; Latest telemetry có sampleSource=dht20, sensorValid=true.
5. So ba nơi trong cùng lượt đo: Serial, LCD, Device A.
6. Thử thiếu cảm biến khi đã ngắt nguồn để rút dây, rồi cấp lại: log báo lỗi, sensorValid=false; không gửi 0°C giả.
7. Thiếu LCD không được làm dừng MQTT. Có thể đặt LcdEnabled=false nếu chưa có LCD.

Khi đọc lỗi, server có thể vẫn giữ temperature cũ vì bản tin lỗi không ghi đè số đo. Kiểm tra sensorValid và timestamp của temperature; không chỉ nhìn còn một con số trên dashboard.

## Chặng 4 — B nhận lệnh Manual và web LAN

1. Nạp B environment yolo_uno, không dùng environment fan_test.
2. Chờ log WIFI IP/channel và MQTT Da ket noi va dang ky RPC/OTA.
3. Devices > Fan Control B > Latest telemetry: fanOn=false, mode=manual, outputConfigured=true.
4. Thêm điều khiển dashboard theo coreiot/README.md: setFan params true và false, target Device B.
5. Bấm ON: quạt quay, Serial fan ON, telemetry fanOn=true.
6. Bấm OFF: cả ba phải OFF.
7. RESET B: phải Manual/OFF. Không tự bật lại theo lệnh cũ.
8. Mở http://<IP_B>/ trên điện thoại/laptop cùng LAN.
9. Chọn Manual, Bật quạt, Tắt quạt; trang tự cập nhật trạng thái.
10. Bật từ web, tắt từ dashboard rồi quan sát web phải hiện OFF.

Trang web là HTTP nội bộ trên B, không phải dashboard CoreIOT. Chưa có đăng nhập web trong phạm vi demo; không mở cổng Internet vào B. Không giả định dashboard public cho phép RPC: thử điều khiển bằng tài khoản có quyền trên CoreIOT.

RPC sử dụng:

    {"method":"setFan","params":true}
    {"method":"setFan","params":false}
    {"method":"setMode","params":"manual"}
    {"method":"setMode","params":"auto"}

true/false phải là boolean JSON. Params của setMode là chuỗi, không phải object. Nếu dùng widget cần method đọc trạng thái, getFan trả boolean.

## Chặng 5 — Ghép ESP-NOW và Auto

1. Điền MAC B vào BOARD_A_PEER_MAC ở secrets A.
2. Điền MAC A vào BOARD_B_PEER_MAC ở secrets B.
3. Build/Upload lại cả hai. Không lấy MAC router hoặc địa chỉ IP để điền.
4. Giữ hai board cùng AP 2.4 GHz; so channel trên Serial.
5. B cần log ESP-NOW sẵn sàng, A cần log peer B và MAC_ACK khi gửi.
6. A chọn yolo_uno_sequence, Build/Upload. B vẫn dùng yolo_uno.
7. Chuyển B sang Auto trên web hoặc RPC setMode auto.
8. Quan sát theo bảng; bắt đầu từ lúc A gửi 29°C để dễ đối chiếu.

| Nhiệt độ A | Quạt B |
|---|---|
| 29°C | OFF |
| 33°C | ON |
| 31°C | Giữ ON |
| 29°C | OFF |

9. Đối chiếu seq ở log A gửi và B nhận, mỗi seq đếm một lần.
10. Ở Auto thử setFan từ dashboard: trả lỗi auto_mode, không thực hiện lệnh tay.
11. Khi quạt ON, cho A ngừng gửi/rút USB A. Sau 15 giây không có mẫu mới B phải OFF.
12. Cắm lại A: bootId mới được nhận, Auto tiếp tục. RESET B thì B trở về Manual, cần chọn Auto lại.
13. Chuyển về Manual: B OFF rồi mới nhận lệnh ON/OFF tay.
14. Khi quay xong, nạp lại A yolo_uno để dùng cảm biến thật.

A vẫn gửi telemetry lên CoreIOT đồng thời với ESP-NOW. MAC_ACK là xác nhận tầng MAC; phải xem log B và quạt để xác nhận ứng dụng đã nhận/xử lý. Gói trùng không gia hạn timeout.

## Chặng 6 — T12/T13 cảnh báo và thông báo

Làm theo coreiot/README.md; không sửa code đo nhiệt độ để tự gửi email.

1. Giữ đường lưu telemetry/time series trên RuleChain.
2. Chỉ rẽ nhánh Device A, kiểm tra sensorValid và temperature hợp lệ.
3. Tạo HIGH_TEMPERATURE khi >32°C; xóa khi <=31°C.
4. Gửi thông báo ở lần alarm được tạo mới, không gửi ở mỗi bản tin nóng.
5. Dùng A yolo_uno_sequence để thử. Phải thấy alarm mới ở 33 và clear ở 31.
6. Đối chiếu thông báo trên tài khoản nhận và timestamp.
7. Nếu instance không có kênh email, chọn thông báo Web nếu được cấp. Không xem “alarm đã tạo” là bằng chứng “người nhận đã nhận thông báo”.

Ngưỡng alarm trên server khác Auto B: đúng 32°C có thể làm B bật quạt nhưng chưa tạo alarm. Đây là hai quy tắc riêng đã chọn trong spec.

## Chặng 7 — Mất server nhưng vẫn còn LAN

1. Giữ AP và các board cùng mạng.
2. Ngắt đường Internet hoặc đường tới server trong môi trường thử, không tắt AP.
3. Manual trên web phải vẫn bật/tắt được.
4. Auto vẫn dùng ESP-NOW nếu A/B còn cùng channel.
5. Nối server lại, B đăng ký lại RPC và gửi trạng thái hiện tại.
6. Dashboard cần có timestamp mới; không đánh giá theo số cũ đã lưu.

AP tắt hoặc board quét Wi-Fi là tình huống khác vì radio có thể đổi channel. Source chưa bảo đảm Auto xuyên mọi thay đổi AP/channel.

## Chặng 8 — OTA B 1.0.0 lên 1.1.0

Xem thêm Board_B_PlatformIO/docs/OTA_CoreIOT.md.

1. B đang chạy environment yolo_uno, firmwareVersion=1.0.0, quạt điều khiển được.
2. Giữ cùng GPIO/MAC/Wi-Fi/token/partition trong source.
3. Build yolo_uno_ota_v110, **không Upload USB bản 1.1.0**.
4. Lấy file .pio/build/yolo_uno_ota_v110/firmware.bin trong project B.
5. CoreIOT tạo firmware package: title BTL_Fan_B, version 1.1.0, checksum SHA256.
6. Tải đúng file ứng dụng firmware.bin và gán cho Device Fan Control B.
7. B hỏi metadata hoặc nhận thông báo, tải chunk, giữ Manual/OFF trong lúc OTA.
8. Xem Serial/fw_state: DOWNLOADING → DOWNLOADED → VERIFIED → UPDATING → reboot.
9. Sau boot: firmwareVersion/current_fw_version=1.1.0, fw_state=UPDATED.
10. Thử ON/OFF và web lại để xác nhận code mới hoạt động.

Server lớp cần hỗ trợ metadata/chunk OTA tương thích và tài khoản có quyền tạo/gán package. Source có client thực tế nhưng chưa xác minh qua instance CoreIOT của lớp. Không có menu/quyền/topic thì ghi nhận đúng là chưa nghiệm thu T14, không thay demo bằng nạp USB.

Ảnh sai checksum/quá lớn/title sai bị từ chối. Mất mạng khi tải làm abort phiên và về Manual/OFF; có lịch thử lại. Chưa có rollback theo kiểm tra sức khỏe ứng dụng sau boot; giữ USB để khôi phục khi thử firmware mới.

## Chặng 9 — Modbus chỉ khi có phần cứng

Board_A_PlatformIO/docs/Modbus_RS485.md hướng dẫn model, slave ID, baud/parity, register, kiểu dữ liệu và scale.

Firmware có nhánh đọc Modbus thật nhưng chưa thể điền thông số cảm biến khi chưa có model. Bộ kit đang có DHT20 không tự có RS485. UART/register/scale đang để chưa cấu hình; không tự đoán giá trị để ghi T02 hoàn thành.

Sau khi đọc raw đúng, nạp yolo_uno_modbus và thử cả Serial → CoreIOT → ESP-NOW/Auto. Ghi ít nhất một ca mất phản hồi và phục hồi.

## Các file cần sửa khi có thay đổi

| Muốn đổi | File |
|---|---|
| Wi-Fi, token, MAC peer | secrets riêng của mỗi board |
| Cổng quạt | secrets B: BOARD_B_FAN_S1/BOARD_B_FAN_S2 |
| Chiều quay | B include/board_config.h: FanReverse |
| LCD/chân I2C | A include/board_config.h |
| Ngưỡng Auto/timeout | B include/board_config.h |
| Ngưỡng alarm | Script Filter/node trên CoreIOT |
| Nguồn thật/số giả/dãy test/Modbus | Chọn environment A |
| Version OTA | Environment B hoặc BOARD_B_FIRMWARE_VERSION |

Sau mọi thay đổi firmware đều phải Build và Upload lại, trừ version OTA được cài qua gói server. Đổi file trên laptop không làm board đang chạy tự thay đổi.

## Kiểm tra lại source và ghi minh chứng

- Test logic không cần kit: python3 tools/run_checks.py.
- Thêm build mọi environment: python3 tools/run_checks.py --build.
- Checklist kit: docs/TEST_CHECKLIST.md.
- Tìm lỗi nhanh: docs/TROUBLESHOOTING.md.
- Hiểu code/task: docs/CODE_GUIDE.md.
- Phân công buổi nạp: docs/HANDOFF.md.
- Nguồn đối chiếu: docs/REFERENCES.md.

Quay mỗi luồng trong cùng khung hình hoặc chuyển máy quay liên tục giữa dashboard/log/quạt, giữ nguyên thứ tự lệnh và phản ứng. Chưa đo thì để trống độ trễ/kết quả trong checklist; không điền số dự kiến thành kết quả thực nghiệm.
