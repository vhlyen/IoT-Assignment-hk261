# Nguồn đối chiếu và phần phát triển

## Tài liệu của nhóm

1. GuideFile_BTL_IoT.docx trong BTL_IoT_261, đọc lại từ Drive cho gói bàn giao:
   https://docs.google.com/document/d/1OnzuQw9wtjeY3fhU1V4zOLspo2OwjKNa/edit
2. Sketch Arduino của bạn phụ trách A dùng DHT20/LCD/MQTT, nguồn ban đầu để chuyển PlatformIO:
   https://drive.google.com/file/d/1AhTZri5XS2fwbrskl8zokuhqzUNzFt_O/view
3. Project announcement của môn: đối chiếu T06/T07/T11/T12/T13/T14/T02 và yêu cầu minh chứng.

Không sao chép token/mật khẩu có thể nằm trong tài liệu cũ vào source công khai. Các ví dụ trong gói đều là placeholder.

## Pinout và module OhStem

- Header YoloUNO chính thức, dùng để xác minh D7=GPIO10, D8=GPIO17, SDA11/SCL12 và các cổng còn lại:
  https://github.com/AITT-VN/ohstem_arduino_board/blob/main/ohstem_esp32-2.0.11/variants/yolo_uno/pins_arduino.h
- Module quạt mini GND/VCC/S1/S2:
  https://docs.ohstem.vn/en/latest/module/dong-co/quat-mini.html
- Quạt thông minh YoloUNO, cắm D7–D8:
  https://docs.ohstem.vn/en/latest/yolo_uno/smart_home_uno/mini_fan.html

Giá trị GPIO được khai báo rõ trong source, không dựa vào macro D7 của target ESP32 DevKit chung. Firmware dùng chức năng ON/OFF đã chọn; chưa có PWM tốc độ.

## Framework, giao tiếp và thư viện

- PlatformIO chuyển ino sang cpp:
  https://docs.platformio.org/en/stable/faq/ino-to-cpp.html
- Target ESP32-S3 dùng trong gói:
  https://docs.platformio.org/en/latest/boards/espressif32/esp32-s3-devkitc-1.html
- ESP-NOW SDK tương ứng họ IDF4.4:
  https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/network/esp_now.html
- DHT20:
  https://github.com/RobTillaart/DHT20
- LCD:
  https://github.com/duinoWitchery/hd44780
- PubSubClient:
  https://pubsubclient.knolleary.net/api.html
- ArduinoJson6:
  https://arduinojson.org/v6/api/
- ModbusMaster:
  https://github.com/4-20ma/ModbusMaster

## Server và OTA

- CoreIOT:
  https://coreiot.io/docs/
- MQTT RPC:
  https://thingsboard.io/docs/reference/mqtt-api/rpc/
- MQTT attributes/firmware API tham khảo:
  https://thingsboard.io/docs/edge/reference/apis-and-sdks/mqtt-api/
- OTA:
  https://thingsboard.io/docs/user-guide/ota-updates/
- Client SDK tham khảo chuỗi xử lý OTA:
  https://github.com/thingsboard/thingsboard-client-sdk/blob/master/src/OTA_Handler.h
- ESP32 Update:
  https://github.com/espressif/arduino-esp32/tree/2.0.17/libraries/Update

Tài liệu ThingsBoard giúp triển khai giao thức; không chứng minh instance CoreIOT lớp bật đủ quyền/API. Cần test thực tế package/attributes/chunk trước khi ghi T14 hoàn thành.

## Phần được viết/chỉnh cho project

Chia task và snapshot/mutex, dữ liệu lỗi, giao thức packet A/B, policy Manual/Auto, driver quạt hai chân, self-test, HTTP/API, client OTA, các script RuleChain, test và hướng dẫn bàn giao.

Có hỗ trợ AI trong quá trình phát triển/chú thích/kiểm tra. Nhóm cần tự đọc, thử trên phần cứng và ghi nhận phần tham khảo/phần phát triển trong report theo yêu cầu môn, cùng kết quả thực tế của nhóm.
