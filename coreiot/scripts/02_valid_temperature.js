// A gửi sensorValid=false khi đọc lỗi. Không dùng temperature cũ hoặc số 0 tự tạo.
// Chỉ nhận number hữu hạn, còn mới theo quy ước source A.
return msg.sensorValid === true &&
       typeof msg.temperature === "number" &&
       isFinite(msg.temperature) &&
       typeof msg.sampleAgeMs === "number" &&
       msg.sampleAgeMs >= 0 && msg.sampleAgeMs <= 15000;
