# N06 — Dashboard tự thiết kế, phát hiện và lưu sự kiện trên Board B

Phiên bản mới: **1.2.0**, environment **yolo_uno_n06**. Đọc file này trước các hướng dẫn phiên bản cũ.

## 1. Phần đã triển khai

- Web HTML/CSS/JavaScript chạy trực tiếp trên ESP32-S3 B, không cần CDN, app điện thoại hoặc board thứ ba.
- Giữ Manual, Auto, ESP-NOW, MQTT/RPC CoreIOT và OTA của project trước.
- Phát hiện nhiệt độ cao **>=32°C**, trở về bình thường **<=30°C**. Khoảng 30–32°C giữ trạng thái trước.
- Phát hiện không nhận được mẫu mới quá **15 giây**, dữ liệu phục hồi, mẫu cảm biến không hợp lệ và hợp lệ trở lại.
- Ghi chuyển chế độ, đầu ra quạt ON/OFF, đổi nguồn dữ liệu thật/giả lập và B khởi động.
- Ghi khi có chuyển trạng thái, không ghi lặp theo mỗi mẫu hoặc mỗi lần tải trang.
- Bảng lịch sử 64 sự kiện gần nhất, dòng mới nhất ở trên, lọc theo nhóm và tải CSV.
- Lưu lịch sử trên LittleFS của B, còn sau reset/rút nguồn nếu đã lưu xong. Hai file luân phiên + CRC32 để có thể dùng bản trước nếu bản mới bị ghi dở.
- Hiển thị rõ nguồn **Cảm biến / Giả lập / Chưa có**, không dùng nhiệt độ cũ làm giá trị của sự kiện mất dữ liệu.
- Giờ Việt Nam nếu đồng bộ NTP được; nếu chưa có NTP, dùng **mã phiên + uptime**, không tạo giờ lịch giả.

Đây là phần hướng đến **N06: custom-designed dashboard able to detect and record events**, tối đa 1 điểm theo đề. Điểm do giảng viên đánh giá dựa trên code, báo cáo và demo, không tự động được cộng chỉ vì thêm một bảng.

## 2. Cập nhật đúng project đang chạy

**Chỉ cần cập nhật B. Giữ A và dây DHT20/LCD như hiện tại.** Dùng chính hai board bạn đã ghép chạy thành công.

1. Giữ lại thư mục source B cũ làm bản dự phòng.
2. Trên CoreIOT mở **Devices → Fan Control B → Details → Edit**. Nếu đang có **Assigned firmware / Firmware** trỏ đến bản 1.1.0 cũ, bỏ gán package đó và Save trước khi nạp 1.2.0. Code OTA cũ kiểm tra version khác nhau, không tự chặn hạ phiên bản: nếu còn package cũ, B có thể tự tải 1.1.0 và mất giao diện N06.
3. Giải nén `Board_B_N06_v120.zip` vào thư mục riêng; mở **Board_B_N06_v120**, nơi có `platformio.ini`, bằng VS Code.
4. Copy **include/board_b_secrets.h** từ source B đang chạy sang **include/** của bản mới. Giữ đúng Wi-Fi, token **Fan Control B**, MAC A và chân quạt. Gói mới chỉ có file example, không chứa mật khẩu/token của bạn.
5. Nếu chưa có file secrets: copy `board_b_secrets.example.h` thành `board_b_secrets.h`, điền cấu hình. Theo log gần nhất: A = **A4:CB:8F:F1:EB:D4**, B = **80:B5:4E:DE:ED:48**. Chỉ dùng các MAC này nếu vẫn là hai board ấy. Trên B phải điền MAC **A**, không phải MAC của B:

```cpp
#define BOARD_B_PEER_MAC {0xA4, 0xCB, 0x8F, 0xF1, 0xEB, 0xD4}
```

6. Quạt vẫn ở D7–D8, hai tín hiệu GPIO10/17. Không cần chuyển dây LCD/DHT20 từ A sang B.
7. Đóng Arduino Serial Monitor; trong VS Code bấm **Stop Monitoring** trước Upload để tránh `Resource busy`.
8. Trong **PlatformIO → Project Tasks → yolo_uno_n06 → General**, bấm **Build**, rồi **Upload**. Chọn đúng board B đang nối cáp dữ liệu. Environment mặc định của gói mới cũng là `yolo_uno_n06`.

Hoặc chạy trong terminal tại thư mục có platformio.ini:

```bash
pio run -e yolo_uno_n06
pio run -e yolo_uno_n06 -t upload
pio device monitor -b 115200
```

9. Mở Serial 115200. Mong đợi có các dòng tương tự (ID/địa chỉ có thể khác):

```text
[B] BTL_Fan_B version=1.2.0 mode=manual fan=OFF
[B][N06] filesystem=1 restored=0 capacity=64 boot=...
[B][N06] #1 BOOT source=none
[B][WEB] http://<IP_B>/
[B][N06] #2 DATA_READY source=sensor
```

`restored=0` là bình thường lần đầu. Sau khi có lịch sử và reset, số restored sẽ lớn hơn 0.

10. Cấp nguồn cả A và B; bảo đảm cùng channel Wi-Fi như lần demo ESP-NOW thành công. Laptop vào mạng truy cập được B. Mở **IP B mới in trên Serial**, không dùng IP cũ nếu đã đổi. Ví dụ trước đây B là `http://10.127.12.99/`, nhưng phải lấy lại từ log.
11. Bạn sẽ thấy tiêu đề **Điều khiển quạt & nhật ký sự kiện**, dòng **Firmware 1.2.0**, nút **Xuất CSV** và bảng lịch sử. Web cập nhật trạng thái khoảng 1,5 giây/lần, nhật ký khoảng 3 giây/lần.

**Không bấm Erase Flash hoặc Upload Filesystem Image.** Nạp firmware thường là đủ. LittleFS được khởi tạo trong vùng filesystem có sẵn của project B; bảng phân vùng và hai khe app OTA không thay đổi. Nếu bạn đã tự dùng vùng filesystem này cho dữ liệu khác ngoài source đã gửi, sao lưu dữ liệu đó trước vì lần mount đầu có thể format vùng filesystem.

## 3. Test nhanh trước khi quay

### Test A — Nhận mẫu và điều khiển

1. A đang chạy source DHT20 thật. Trên web B, kiểm tra có nhiệt độ, nguồn **Cảm biến**, CoreIOT đã kết nối.
2. B mặc định Manual/OFF sau nạp/reset. Bấm Bật quạt rồi Tắt quạt.
3. Sau tối đa khoảng 3 giây, bảng có **FAN_ON / FAN_OFF**, chế độ manual; quạt thật phải tương ứng.
4. Bấm Auto: bảng thêm **MODE_CHANGED**. Cảnh báo nóng được phát hiện cả trong Manual; chỉ điều khiển tự động mới phụ thuộc Auto.

### Test B — Nhiệt độ cao / trở về bình thường

- Giữ source DHT20 thật nếu đang thay đổi nhiệt độ được. Đưa cảm biến gần chai mát, giữ cảm biến khô, để xuống <=30°C; sau đó đưa ra môi trường ấm để lên >=32°C. Mỗi lần đổi nhiệt độ đợi vài chu kỳ lấy mẫu.
- Khi từ bình thường lên >=32°C: thêm **TEMPERATURE_HIGH**, ô cảnh báo đổi sang nóng; ở Auto quạt ON.
- Giữ nhiệt độ nóng trong nhiều mẫu: không thêm liên tục TEMPERATURE_HIGH.
- Giảm xuống khoảng 31°C: vẫn giữ cảnh báo nóng và trạng thái quạt trước.
- Xuống <=30°C: thêm **TEMPERATURE_NORMAL**, cảnh báo trở về bình thường; ở Auto quạt OFF.
- Nếu B bắt đầu nhận dữ liệu khi nhiệt độ đã >=32°C thì sự kiện nóng xuất hiện ngay, không cần chờ tăng từ mức thấp.

**Cách lặp demo chắc chắn:** dùng environment A `yolo_uno_sequence` bạn đã test trước đây (29 → 33 → 31 → 29, mỗi mức 5 giây). Nạp lại A bằng source cũ đã điền đúng MAC B. Web sẽ ghi **Giả lập**, không được giới thiệu đây là số đo thật. B không cần nạp lại. Sau demo, nạp `yolo_uno` của A để trở lại DHT20 thật. Clip DHT20 thật đã quay trước đó vẫn dùng làm bằng chứng phần cảm biến.

**Phân biệt ngưỡng:** N06 trên B và Auto dùng >=32 / <=30. Rule Chain CoreIOT trước đây dùng >32 / <=31. Vì vậy 31°C có thể làm alarm CoreIOT cleared nhưng N06/Auto vẫn giữ trạng thái nóng/ON. Đây là hai bộ điều kiện khác nhau, không phải lỗi nhật ký.

### Test C — Ngắt A và phục hồi

1. Để Auto đang nhận dữ liệu, tốt nhất lúc quạt đang ON.
2. Chỉ rút nguồn **A**, B và laptop vẫn hoạt động. Không rút nhầm B.
3. Sau khi mẫu cuối cùng trên B hết hạn 15 giây, B tắt quạt trong Auto và ghi **DATA_LOST**. Bảng không gắn nhiệt độ cũ vào sự kiện này; nhiệt độ để trống.
4. Đợi thêm 5–10 giây: không xuất hiện DATA_LOST lặp liên tục.
5. Cấp nguồn lại A. Đợi A boot, nối Wi-Fi và gửi ESP-NOW.
6. Có **DATA_RESTORED**. Nếu mẫu hợp lệ, web hiện lại nhiệt độ. Trong Auto, quạt quyết định theo nhiệt độ vừa nhận.

Nếu B chưa từng nhận được A, sau 15 giây chờ cũng ghi DATA_LOST. Khi nhận được mẫu đầu sau khoảng mất dữ liệu này sẽ ghi DATA_RESTORED.

### Test D — Lưu bền, reset và CSV

1. Tạo vài sự kiện. Chờ web hiện **Đã lưu trên board**; nên chờ thêm 3 giây.
2. Chụp/nhớ vài ID và nội dung sự kiện.
3. Nhấn **RESET trên B** hoặc ngắt/cấp lại nguồn B, không giữ BOOT.
4. B trở về Manual/OFF theo thiết kế cũ. Mở lại web bằng IP hiện tại nếu IP đổi.
5. Các sự kiện trước reset vẫn có; thêm một **BOOT** mới với mã phiên mới. ID tăng tiếp theo lịch sử đã lưu.
6. Bấm **Xuất CSV**. Mở `N06_events_B.csv` trên laptop: phải có ID, loại sự kiện, nguồn, chế độ, đầu ra quạt, nhiệt độ khi hợp lệ.
7. `epoch_utc=0` nghĩa thời điểm sự kiện chưa có NTP; dùng `boot_id` + `uptime_ms` để đối chiếu. Giờ lịch trên web, nếu có, hiển thị theo Asia/Ho_Chi_Minh. Không gán giờ hiện tại cho sự kiện cũ.

Lịch sử giới hạn **64 dòng**: khi đầy bỏ dòng cũ nhất, đây là xoay vòng bình thường. Export CSV nếu muốn giữ dài hơn. Sự kiện chờ ghi trong khoảng 1 giây có thể mất nếu rút nguồn ngay; nếu một lần ghi bị gián đoạn, phần mềm dùng bản CRC hợp lệ còn lại, có thể mất nhóm sự kiện mới nhất. Không cam kết không bao giờ mất dữ liệu khi cắt nguồn.

## 4. Kịch bản quay N06, khoảng 90–150 giây

1. **10 giây:** quay đủ hai board và linh kiện, sau đó web B mới. Nói: “Dashboard tự thiết kế chạy trên B, phát hiện sự kiện cục bộ và lưu lịch sử trên flash.”
2. **25–40 giây:** quay nhiệt độ cao, trở về bình thường và các dòng sự kiện tương ứng. Dùng sequence thì nói rõ “dữ liệu giả lập có kiểm soát”; giữ nguồn Giả lập trong khung hình. Lọc nhóm Nhiệt độ để dễ nhìn, rồi đổi về Tất cả.
3. **30–45 giây:** ngắt A → DATA_LOST → cấp lại A → DATA_RESTORED, quạt và web B cùng thấy trong khung. Thời gian timeout tính từ mẫu cuối; không khẳng định đúng 15 giây từ thao tác rút dây.
4. **20–30 giây:** đợi Đã lưu trên board, reset B, tải lại trang, chỉ ra các dòng cũ và BOOT mới.
5. **10 giây:** Xuất CSV và mở file cho thấy có dữ liệu thật được lưu.

Không cần quay lại Manual/OTA/Rule Chain đã có clip đạt. Có thể tăng tốc đoạn chờ trong video ghép và ghi nhãn tăng tốc, giữ các kết quả quan trọng tốc độ bình thường. Không để token/mật khẩu trong khung hình.

## 5. Bằng chứng đưa vào báo cáo

- Ảnh dashboard có TEMPERATURE_HIGH và TEMPERATURE_NORMAL.
- Ảnh DATA_LOST và DATA_RESTORED, kèm log/clip quạt tắt vì stale_sample.
- Ảnh trước/sau reset hoặc một clip liền thể hiện lịch sử còn lại.
- File CSV xuất từ board, không phải bảng tự điền.
- Sơ đồ/mô tả: dữ liệu ESP-NOW → bộ phát hiện trên B → queue → nhật ký LittleFS → API JSON/CSV → dashboard.
- Tự đánh giá N06: “Dashboard HTML/CSS/JavaScript tự thiết kế trên ESP32-S3, phát hiện các chuyển trạng thái nhiệt độ/dữ liệu và lưu 64 sự kiện, có lọc, xuất CSV và phục hồi lịch sử sau reset.” Ghi rõ các phần đã demo, nguồn thật/giả lập và giới hạn.
- T07 là hiển thị/điều khiển web; bằng chứng bổ sung của N06 là **phát hiện + ghi nhận + truy xuất sự kiện**, không chỉ đổi giao diện.
- Nhóm phải đọc hiểu, kiểm tra kit thật và nêu việc AI hỗ trợ code/tài liệu theo yêu cầu đề.

## 6. Cấu trúc code và kiểm tra

| File | Vai trò |
|---|---|
| include/event_detector.h | Máy trạng thái phát hiện sự kiện, hysteresis và chống ghi trùng |
| include/event_journal.h | 64 bản ghi, định dạng nhị phân, CRC và bộ đếm thế hệ |
| include/event_log.h + src/event_log.cpp | Queue, LittleFS, NTP tùy khả năng mạng và API snapshot |
| src/fan_control.cpp | Gọi observer trong mutex điều khiển; observer không ghi flash |
| src/web_server.cpp | Dashboard, bảng, lọc, /api/events và /api/events.csv |
| src/main.cpp | Khởi tạo nhật ký, task ghi flash riêng |
| tools/check_n06.cpp | Kiểm tra các tình huống phát hiện và journal trên laptop |

Flash không được ghi trong callback ESP-NOW hoặc khi giữ mutex quạt. Queue đầy sẽ bỏ sự kiện và báo số dropped trên web, thay vì làm nghẽn điều khiển. Hai file `/n06_events_a.bin` và `/n06_events_b.bin` nằm trên filesystem của B. Không có chức năng xóa lịch sử trên web trong phiên bản này.

Lệnh kiểm tra logic trên laptop có g++/clang++:

```bash
g++ -std=c++11 -Wall -Wextra -Werror -I include tools/check_n06.cpp -o /tmp/check_n06
/tmp/check_n06
g++ -std=c++11 -Wall -Wextra -Werror -I include tools/check_logic.cpp -o /tmp/check_b_logic
/tmp/check_b_logic
```

JavaScript của dashboard có thể kiểm tra thêm bằng `node tools/check_dashboard.cjs`.

Các kiểm tra máy tính không thay thế việc nạp kit: cần tự xác nhận ESP-NOW/MQTT/quạt/flash thực tế bằng các test trên.

## 7. Xử lý lỗi nhanh

- Vẫn web cũ/firmware1.1.0: kiểm tra đã Upload đúng environment yolo_uno_n06 và đúng board; bỏ package OTA cũ; tải lại trang, dùng đúng IP B mới.
- Không nhận A: kiểm tra MAC peer ở cả hai phía, cả hai board đang có nguồn và cùng channel; espNowReady=true không đồng nghĩa đã nhận dữ liệu.
- Không có thời gian lịch: mạng có thể chặn NTP, vẫn test được bằng bootId + uptime, không cần đổi mạng chỉ để có giờ lịch.
- Chỉ lưu RAM / đang thử lại mãi: kiểm tra log filesystem, bảng phân vùng giống project, không dùng Erase Flash để “sửa nhanh” khi còn cần lịch sử.
- Reset B mất lịch sử: trước reset chưa lưu xong, nạp/format cả filesystem, hoặc đang xem board/IP khác. Kiểm tra restored và boot ID, lưu CSV trước khi thử lại.
- Hạ nhiệt mà vẫn nóng ở31°C: đúng hysteresis; phải xuống <=30°C.
- Trong Manual nhiệt độ cao mà quạt OFF: đúng Manual, nhiệt độ không tự ghi đè lệnh tay.
