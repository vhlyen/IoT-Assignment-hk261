// Script Filter đầu nhánh cảnh báo: chỉ lấy dữ liệu Device A.
// Tên phải trùng Devices > Name. Nếu metadata thiếu deviceName,
// dùng node lọc originator theo Device Room Sensor A thay cho filter này.
return metadata.deviceName === "Room Sensor A";
