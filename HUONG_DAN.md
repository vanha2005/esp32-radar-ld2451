# ESP32, LD2451, NEO-M8N và OLED

Sao lưu các file đã sửa trong repo bằng Git. Chép src/main.cpp, include/ và platformio.ini vào thư mục dự án hiện tại. Gộp các dòng trong .gitignore, đặc biệt include/secrets.h. Mở thư mục chứa platformio.ini trong VS Code.

## Cấu hình

Trong include/settings.h, chọn OLED_SSD1306=0 cho SH1106 hoặc 1 cho SSD1306, GPS_BAUD theo log GPS. APPROACH_RAW=-1 vô hiệu hóa TTC cho đến khi xác minh byte hướng. Điện áp nguồn GPS phụ thuộc bo chuyển tiếp thực tế. Hai phía UART cần chung GND.

## Chân tín hiệu

- Radar TX → D16, RX ← D17. Radar dùng 5 V, UART 3,3 V.
- GPS TX → D25, RX ← D26 (tùy chọn). OLED SDA → D21, SCL → D22.
- Còi D27; xanh D14, vàng D32, đỏ D13. Tất cả là tín hiệu điều khiển tầng công suất tương thích 3,3 V. Chọn LED_ACTIVE_HIGH và BUZZER_ACTIVE_HIGH khớp driver. Mặc định đầu vào tác động mức cao.
- MT3608 chỉ cấp 12 V cho tải. Đo đầu ra khi chưa có tải và kiểm tra lại khi đóng tải. Cấp ESP32 qua một đường nguồn. Nối dây khi đã ngắt nguồn.

## Chọn môi trường

PlatformIO → Project Tasks → chọn đúng môi trường → General → Build / Upload / Monitor (115200).
1. sensors: radar/GPS thật, OLED và Serial. Để các driver 12 V rời mạch. GPS chưa fix hoặc hết hạn hiển thị --.
2. bench: mô phỏng 36 km/h; mỗi pha 4 s, lần lượt 15 m, 9 m, 5 m, mất mục tiêu. LED xanh → vàng chớp và còi bíp → đỏ chớp và còi liên tục → tắt. Giai đoạn này ưu tiên thử LED trước rồi mới nối còi.
3. local: dữ liệu thật và ngõ ra hoạt động. Mất mục tiêu có thể giữ mức cảnh báo tối đa 300 ms từ lần thấy gần nhất; HOLD không hiển thị cự ly cũ.
4. online: như local và thêm MQTT/TLS. Chép include/secrets.example.h thành include/secrets.h, điền Wi-Fi, tên miền broker, cổng TLS, CA gốc PEM và tài khoản MQTT. Cho phép NTP qua Internet. Subscribe topic đã chọn. Không đưa secrets.h lên Git.

Dsafe = v_kmh/3,6 × 1 s + 1,5 m khi v từ 3 km/h. Đỏ khi D ≤ 0,6 Dsafe; vàng khi D ≤ Dsafe. Dưới 3 km/h, không suy ra cự ly 0,8 m từ radar. TTC chỉ kích hoạt khi có mẫu mới, đã xác minh mã hướng, và mục tiêu đang thu hẹp cự ly. Ngưỡng thử TTC vàng ≤3 s, đỏ ≤1,5 s. Lọc ứng viên phía trước theo |góc| ≤10°, độ lệch ngang ≤1,75 m và cự ly ≤50 m; ưu tiên mức nguy cơ cao rồi tới cự ly gần. Các ngưỡng phục vụ thử nghiệm.

Trong Serial, LIVE/TEST chỉ nguồn dữ liệu. NO TARGET là khung hợp lệ rỗng, RADAR OFFLINE là chưa có hoặc quá 2,5 s không nhận khung, OUTSIDE là ngoài vùng lọc. Chỉ trạng thái CLEAR bật đèn xanh. Dữ liệu cũ, mất GPS hoặc dừng xe có trạng thái riêng; nếu TTC đã xác minh, TTC vẫn có thể nâng cảnh báo. Dữ liệu MQTT xuất khoảng 1 Hz với ts (Unix giây), uptime_ms, status, level (0 chưa xác định, 1 xanh, 2 vàng, 3 đỏ), distance_m, speed_kmh, relative_kmh và ttc_s. Trường thiếu dùng null.
