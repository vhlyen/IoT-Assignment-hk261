// T12: <=31°C xóa cảnh báo. Trong khoảng (31,32] giữ trạng thái trước.
// Đây là ngưỡng cảnh báo trên server, khác ngưỡng điều khiển Auto của B.
return msg.temperature <= 31;
