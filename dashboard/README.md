# Dashboard Node-RED cho LD2451

**Bản cũ:** flow này dành cho firmware gửi đến broker MQTT riêng. Firmware hiện tại dùng Blynk; xem [hướng dẫn Blynk](../HUONG_DAN.md#wi-fi-và-dashboard).

1. Chạy Node-RED trên máy tính và mở http://localhost:1880. Flow chỉ dùng node tích hợp sẵn.
2. Chọn **Import → select a file to import** và mở [flow.json](./flow.json). Mở node **Telemetry**, sửa **Broker TLS**: thay `localhost` bằng tên miền broker MQTT/TLS của bạn (ví dụ HiveMQ Cloud), cổng thường là **8883**, rồi nhập tài khoản MQTT được quyền subscribe trong mục **Security**. Giữ xác minh chứng chỉ; nếu broker dùng CA riêng, nạp CA vào cấu hình TLS.
3. Sao chép [secrets.example.h](../include/secrets.example.h) thành `include/secrets.h`. Điền tên Wi-Fi **2,4 GHz**, mật khẩu, hostname/cổng broker, tài khoản được quyền publish và CA dạng PEM. Có thể dùng chuỗi nhiều dòng `R"PEM(…nội dung PEM…)PEM"` cho CA. Tệp chứa mật khẩu đã được Git bỏ qua. Topic mặc định của cả hai bên: `doan/ld2451/telemetry`; dùng một topic riêng cho mỗi ESP32.
4. **Deploy** flow, nạp bản **local** như trước và mở http://localhost:1880/hanh-trinh/view. Serial hiện `MQTT connected` khi thiết bị đã vào broker. Wi-Fi cần truy cập Internet để đồng bộ thời gian NTP cho TLS.

Dashboard hiển thị tốc độ GPS, cự ly radar, trạng thái cảnh báo và hai đồ thị 120 giây. Số đo chưa có hiện dấu gạch; sau 4 giây không nhận bản tin, trang báo mất dữ liệu. Khi mất mạng, ESP32 vẫn cảnh báo tại chỗ và chỉ giữ mẫu MQTT mới nhất, không gửi lại toàn bộ lịch sử.
