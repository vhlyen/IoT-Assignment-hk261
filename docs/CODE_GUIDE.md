# Đọc source theo luồng, không cần hiểu mọi file ngay

## Liên hệ với lab

- setup và xTaskCreate: giống cách tạo công việc chạy song song ở lab FreeRTOS.
- vTaskDelay/vTaskDelayUntil: nhường CPU và định thời, không phải dừng toàn bộ ESP32.
- global.h/global.cpp: vai trò vùng dữ liệu dùng chung. Bản này dùng cả struct + mutex để các trường không bị đọc lệch lượt.
- WebServer: route trả HTML/JSON giống lab web; task riêng để không chờ MQTT.
- PubSubClient: MQTT trực tiếp; token đi vào username của thiết bị.
- Thư viện/hardware pins được khai báo trong PlatformIO thay vì trông chờ file còn có trên máy một thành viên.

Bộ source không khẳng định là bản sao y hệt các manual: các phần đồng thời, dữ liệu lỗi, giao thức A/B và OTA được viết thêm cho project.

## Đọc A theo thứ tự

1. include/board_config.h: nguồn đo, I2C, thời gian và MAC peer.
2. src/main.cpp: tạo mutex, task cảm biến và task mạng.
3. include/global.h: một SensorSample gồm số đo, seq, nguồn, cờ valid, thời điểm.
4. src/temp_humi_monitor.cpp: đọc nguồn đang chọn, cập nhật LCD, ghi snapshot.
5. src/coreiot_client.cpp: lấy snapshot mới, gửi JSON lên server.
6. src/espnow_sender.cpp: lấy cùng snapshot, đóng gói24 byte, gửi tới B.

Một mẫu được lấy một lần rồi hai đường gửi dùng bản sao đó. MQTT không đọc trực tiếp cảm biến lần nữa. Khi cảm biến lỗi, task vẫn tạo lượt seq mới với valid=false để B có thể OFF ngay thay vì đợi timeout.

## Đọc B theo thứ tự

1. include/fan_policy.h: các quy tắc, chưa dính tới mạng hoặc GPIO.
2. include/fan_output.h: ON/OFF thành S1/S2, không có HIGH/HIGH.
3. src/fan_control.cpp: mutex bảo vệ policy, áp dụng GPIO.
4. src/espnow_receiver.cpp: lọcMAC, chépqueue, giải mã packet, đưa mẫu vào policy.
5. src/coreiot_client.cpp: nhận setFan/setMode, gọi cùng policy, gửi snapshot.
6. src/web_server.cpp: HTTP cũng gọi cùng commandFan/commandMode.
7. src/mqtt_ota.cpp: giữ quạtOFF khi tải/kiểmtra/commit ảnh.

Web/RPC không giữ một biến fanOn riêng để đoán trạng thái. Cùng một bộ điều khiển nên lệnh từ nguồn này được nguồn kia nhìn thấy sau lần làm mới.

## Các khái niệm trong comment

| Từ | Nghĩa ở project |
|---|---|
| Task | Một luồng công việc được FreeRTOS lập lịch |
| Mutex | Khóa ngắn để một lần chỉ một task cập nhật/đọc bộ trạng thái |
| Queue | Hàng đợi truyền dữ liệu từ callback Wi-Fi sang task xử lý |
| Snapshot | Bản sao đủ trường của một thời điểm/lượt đo |
| Callback | Hàm SDK gọi khi có sự kiện, không nên chờ mạng/delay lâu trong đó |
| seq | Số thứ tự lượt đo A; retry không tạo seq mới |
| bootId | Nhận biết A vừa reset, cho phép seq bắt đầu lại |
| revision | Số lần trạng thái B đổi, giúp MQTT biết cần gửi |
| MAC_ACK | Xác nhận tầng radio; chưa chứng minh logic B đã chấp nhận packet |
| RPC | Server yêu cầu B thực hiện method với params |
| Metadata OTA | Title/version/size/checksum từ package được server gán |
| Chunk | Một đoạn nhị phân của firmware, mặc định1024 byte |
| Commit OTA | Chọn ảnh đã kiểm tra làm ảnh boot tiếp theo |

## Điều quan trọng khi sửa

- Giữ key temperature của A, fanOn/mode của B và tên RPC theo hợp đồng.
- Không thay cấu trúc packet trên một board mà quên board kia.
- Không kéo dài timeout từ gói trùng.
- Không gửi 0°C khi cảm biến đọc lỗi.
- Không gọi MQTT từ task web hoặc callback ESP-NOW.
- Không giữ mutex khi tải firmware/I2C/chờsocket; mutex chỉ bao thao tác trạng thái.
- Không tăng version trên telemetry bằng giá trị server gán khi code mới chưa thực sự boot.
- Không sửa ngưỡng alarm ở B rồi nghĩ đã đổi RuleChain; hai nơi độc lập.

## Hành vi lỗi được chọn

Manual giữ lệnh tay dù mẫu A mất; Auto thiếu/lỗi mẫu thìOFF. OTA bắt đầu chuyển Manual/OFF; lỗi tải về Manual/OFF. ResetB luônManual/OFF. Các lựa chọn này phục vụ demo đã thống nhất, không phải cam kết an toàn cho mọi ứng dụng ngoài môn học.
