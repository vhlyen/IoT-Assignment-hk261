// API khởi tạo/nhận radio. Gọi begin sau WiFi.mode(WIFI_STA). Xem src/espnow_receiver.cpp.
#pragma once
bool beginEspNowReceiver();
void espnow_receiver_task(void*);
bool espNowReady();
