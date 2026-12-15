// T12: trên 32°C mới tạo HIGH_TEMPERATURE; đúng 32°C chưa tạo.
// Chỉ gọi sau filter kiểm tra Device A và mẫu hợp lệ.
return msg.temperature > 32;
