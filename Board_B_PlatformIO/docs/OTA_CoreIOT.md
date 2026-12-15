# T14: Cập nhật B từ 1.0.0 lên 1.1.0 qua CoreIOT

Mục tiêu: B đang chạy code 1.0.0, nhận firmware mới từ server qua Wi-Fi/MQTT, tự khởi động vào 1.1.0 rồi tiếp tục nhận lệnh quạt. Phần này cần tài khoản lớp có quyền tạo và gán gói firmware.

## 1. Chuẩn bị bản đang chạy

1. Chốt S1/S2 của quạt (mặc định GPIO10/17), chiều quay FanReverse và Wi-Fi/token trong source.
2. Dùng cùng cấu hình đó cho cả hai phiên bản. Chọn yolo_uno, Build và Upload qua USB.
3. Kiểm tra Serial và Latest telemetry: firmwareVersion 1.0.0, mode manual, fanOn false.
4. Test ON/OFF bằng RPC và web. Bản đang chạy phải còn OtaEnabled = true.
5. Kiểm tra partition của project có otadata, app0 và app1. Không chuyển layout khi làm demo OTA.

Lệnh:

    pio run -e yolo_uno
    pio run -e yolo_uno -t upload

## 2. Build bản mới

Chọn yolo_uno_ota_v110, chỉ Build:

    pio run -e yolo_uno_ota_v110

File ứng dụng cần tải lên CoreIOT:

    .pio/build/yolo_uno_ota_v110/firmware.bin

Đây là file chương trình ứng dụng, không phải bootloader.bin, partitions.bin hoặc ảnh gộp flash. Environment này định nghĩa BOARD_B_FIRMWARE_VERSION = 1.1.0. GPIO/MAC/token vẫn lấy từ cùng file cấu hình của bạn.

Không bấm Upload USB bản 1.1.0 nếu đang cần chứng minh quá trình OTA.

## 3. Tạo và gán gói trên CoreIOT

Tên menu có thể là OTA updates/Firmware tùy instance. Nếu tài khoản không có menu/quyền thì nhờ giảng viên hoặc quản trị cung cấp; firmware không tự tạo quyền được.

1. Tạo firmware package.
2. Title phải là BTL_Fan_B, đúng cả chữ hoa/thường.
3. Version là 1.1.0.
4. Chọn checksum SHA256. Firmware này kiểm tra SHA256, không nhận package dùng thuật toán khác.
5. Tải file firmware.bin ứng dụng đã Build.
6. Gán package cho Device Fan Control B. Khi thử lần đầu nên gán riêng Device B để tránh ảnh hưởng Device khác.
7. B đang online sẽ nhận thông báo thuộc tính hoặc hỏi lại metadata trong khoảng 60 giây.

Không cần dán URL file tải vào code. B xin metadata và chunk qua MQTT bằng token Device B.

## 4. Quan sát quá trình

B chuyển Manual/OFF trước khi tải. Web vẫn đọc trạng thái; lệnh đổi quạt/mode bị từ chối trong lúc cập nhật.

Các trạng thái fw_state gửi qua telemetry:

| Trạng thái | Ý nghĩa |
|---|---|
| DOWNLOADING | Đang tải chunk vào khe OTA chưa chạy |
| DOWNLOADED | Nhận đủ số byte |
| VERIFIED | SHA256 khớp metadata |
| UPDATING | Ảnh firmware hợp lệ, đã chọn khe boot mới |
| UPDATED | Sau reboot, phiên bản thực tế đúng phiên bản được gán |
| FAILED | Có lỗi; xem fw_error trên server hoặc Serial |

B có thêm fw_progress và targetFirmwareVersion trong lúc có gói. Trạng thái trung gian chạy nhanh và dùng MQTT QoS 0 nên cần quay Serial, không dựa vào việc trang Latest telemetry giữ đủ mọi bước.

Sau reboot, xác nhận firmwareVersion và current_fw_version đều 1.1.0. Thử setFan ON/OFF và web lần nữa; kiểm tra mức đầu ra thực tế.

## 5. Cách tải và kiểm tra

- Server cung cấp fw_title, fw_version, fw_size, fw_checksum, fw_checksum_algorithm.
- B subscribe thông báo shared attributes và xin một snapshot đầy đủ.
- B subscribe v2/fw/response/+/chunk/+.
- Mỗi yêu cầu gửi tới v2/fw/request/<requestId>/chunk/<index>, payload là 1024.
- B chỉ nhận chunk đúng requestId và index hiện tại; chunk cũ/trùng không được ghi lần nữa.
- Timeout mỗi chunk 10 giây, tối đa 3 lần yêu cầu.
- SHA256 được tính tăng dần; chỉ gọi kết thúc/đổi ảnh boot sau khi nhận đủ và checksum khớp.
- Có kiểm tra kích thước khe OTA và ảnh chương trình của ESP32.

Đây là đường OTA MQTT tương thích ThingsBoard. Source đã có phần client thực tế nhưng cần chạy kiểm tra với API OTA mà instance CoreIOT lớp cung cấp. Những topic RPC/telemetry đã chạy không tự chứng minh topic firmware cũng được hỗ trợ.

## 6. Thử lỗi

| Ca thử | Kết quả cần quan sát |
|---|---|
| Ngắt đường mạng khi tải | FAILED hoặc tiếp tục nếu phiên vẫn hoạt động; firmware đang chạy vẫn boot được |
| Timeout chunk | Thử lại tối đa 3 lần, sau đó FAILED |
| Checksum sai | Không commit ảnh vừa tải, giữ firmware cũ |
| Gói quá lớn | Từ chối trước khi tải |
| Title không khớp | Từ chối package |
| .bin chưa đổi phiên bản nhưng metadata ghi 1.1.0 | Sau reboot báo mismatch; checksum gói đó bị chặn để tránh lặp flash cùng ảnh sai |

Sau lỗi tải/ghi, B về Manual/OFF; người dùng có thể điều khiển lại và thử package hợp lệ. Gói lỗi tạm thời có thể được thử lại sau ít nhất 60 giây khi metadata được hỏi lại.

Nếu bị version mismatch, Build lại file .bin với đúng environment/phiên bản và tạo/gán package có checksum mới. B lưu checksum của ảnh sai, không tự lặp cập nhật đúng ảnh đó. Có thể cần tạo phiên bản package mới nếu server không cho thay nội dung của version cũ.

Firmware cập nhật không có cơ chế kiểm tra sức khỏe tự động/rollback ứng dụng đã boot. Kiểm tra SHA256 và ảnh chương trình không bảo đảm logic của code mới không có lỗi; giữ USB để khôi phục khi thử bản mới.

## Minh chứng báo cáo

Quay trong cùng lượt: firmwareVersion 1.0.0 → gán package → log tải/verify/reboot → firmwareVersion 1.1.0 → ON/OFF. Ghi thời gian từ lúc gán tới lúc server nhận phiên bản mới. Không tính nạp USB bản 1.1.0 là OTA.
