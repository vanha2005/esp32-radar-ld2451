# Xây dựng hệ thống giám sát và cảnh báo khoảng cách an toàn giữa các phương tiện

Đồ án ngành Kỹ thuật máy tính, Khoa Điện tử – Viễn thông, Trường Đại học Công nghệ, Đại học Quốc gia Hà Nội. Sinh viên thực hiện **Nguyễn Văn Hà** (23020805), giảng viên hướng dẫn **TS. Nguyễn Văn Thắng**.

[Báo cáo PDF](report_do_an_nganh/23020805_NguyenVanHa_BaoCaoDoAnNganh.pdf) · [Bản Word](report_do_an_nganh/23020805_NguyenVanHa_BaoCaoDoAnNganh.docx) · [Minh chứng](report_do_an_nganh/minh_chung/) · [Các mốc trong video](report_do_an_nganh/nguon/HUONG_DAN.txt)

## Mục tiêu và kiến trúc

Nguyên mẫu dùng radar FMCW HLK-LD2451 để theo dõi mục tiêu phía trước xe máy. ESP32 kết hợp cự ly và vận tốc tương đối từ radar với tốc độ xe gắn radar do GPS cung cấp. Mục tiêu có mức cảnh báo cao nhất quyết định tín hiệu tại xe. Thiết bị không điều khiển phanh hoặc tay ga.

```mermaid
flowchart LR
    P[Pin dự phòng] -->|USB| E[ESP32]
    R[HLK-LD2451] -->|UART2| E
    G[GPS NEO-7M] -->|UART1 RMC| E
    E -->|UBX| G
    E -->|I²C| O[OLED]
    E -->|Lệnh GPIO| L[Đèn và còi]
    E -->|USB Serial| S[Serial Monitor]
    E -->|Wi-Fi và MQTT/TLS| B[Blynk IoT]
```

ESP32 xử lý bản tin và điều khiển cảnh báo tại chỗ. Các tác vụ hiển thị và truyền mạng nhận dữ liệu qua hàng đợi riêng. Khi mạng gián đoạn, đường điều khiển tại xe tiếp tục xử lý dữ liệu cảm biến.

## Phần cứng và kết nối

Mô hình sử dụng bo ESP32 có hai hàng 15 chân kết nối, cổng USB Type-C và đế mở rộng 30P. Pin dự phòng cấp nguồn cho bo qua cáp USB. Mô hình không dùng mạch tăng áp rời. Bảng dưới đây ghi cấu hình trong [settings.h](include/settings.h) theo phía ESP32.

| Thành phần | Chân ESP32 | Đường tín hiệu |
|---|---|---|
| Radar HLK-LD2451 | RX2 GPIO16, TX2 GPIO17 | TX radar → GPIO16, GPIO17 dự phòng cho RX radar. 115200 baud, 8N1 |
| GPS u-blox NEO-7M | RX1 GPIO32, TX1 GPIO33 | TX GPS → GPIO32, GPIO33 → RX GPS. 9600 baud, 8N1 |
| OLED 1,30 inch I²C | SDA GPIO21, SCL GPIO22 | SDA → SDA, SCL → SCK. Dò 0x3C và 0x3D |
| LED xanh, vàng, đỏ | GPIO25, GPIO26, GPIO27 | Lệnh bật ở mức cao |
| Còi | GPIO14 | Lệnh bật ở mức cao |
| Mốc điện áp | GND | Nối chung GND giữa các khối giao tiếp |

Các chân GPIO trong sơ đồ là tín hiệu logic. Kiểm tra điện áp và dòng của tải, sử dụng tầng điều khiển phù hợp. Không đưa điện áp nguồn tải vào GPIO. Chương trình chọn trình điều khiển SH1106 128 × 64 của U8g2. Ảnh bo OLED xác nhận kết nối I²C, chưa xác định mã IC vật lý.

## Thuật toán cảnh báo

1. [Bộ đọc radar](include/radar.h) kiểm tra đầu khung, độ dài, số mục tiêu và đuôi khung. Cự ly `D` được mã hóa theo mét nguyên. [Bộ đọc GPS](include/gps.h) kiểm tra checksum và trạng thái định vị của bản tin RMC.
2. [Hàm evaluate](include/logic.h) giữ mục tiêu thỏa cả ba điều kiện `D ≤ 100 m`, `|θ| ≤ 10°` và `|D sin θ| ≤ 1,75 m`. Đây là giới hạn phần mềm. Hành lang lọc phụ thuộc hướng đặt anten.
3. Khi tốc độ GPS hợp lệ và `v ≥ 3 km/h`, ngưỡng khoảng cách là `Dsafe = (v / 3,6) × 1 s + 1,5 m`. Dưới ngưỡng tốc độ này, nhánh khoảng cách bị vô hiệu hóa. Nguyên mẫu chưa triển khai Dstop = 0,8 m.
4. Khi `dir = 1` và `Vrel > 0`, thời gian tới va chạm là `TTC = 3,6 × D / Vrel` (giây), với Vrel tính bằng km/h. Nhánh này có thể phát cảnh báo khi GPS chưa định vị. Hằng `APPROACH_RAW` diễn giải hướng trong bản tin, không thay đổi chế độ phát hiện của radar.
5. Từng mục tiêu nhận mức cao hơn giữa hai nhánh. ESP32 ưu tiên mức cao nhất, sau đó ưu tiên cự ly nhỏ hơn. Nếu cả hai bằng nhau, chương trình giữ mục tiêu xuất hiện trước.

| Mức | Điều kiện khi có mục tiêu hợp lệ | Lệnh đèn và còi |
|---|---|---|
| 3 · DANGER | D ≤ 0,6 × Dsafe hoặc TTC ≤ 1,5 s | Đỏ bật 50 ms, tắt 50 ms. Còi liên tục |
| 2 · CAUTION | Chưa đạt mức 3 và thỏa ít nhất một điều kiện (D ≤ Dsafe hoặc TTC ≤ 3 s) | Vàng bật 250 ms, tắt 250 ms. Còi bật 100 ms mỗi giây |
| 1 · CLEAR | Dsafe hợp lệ, D > Dsafe và TTC không kích cảnh báo | Xanh liên tục, còi tắt |
| 0 · UNKNOWN | Không đủ dữ liệu để kết luận và không có cảnh báo được giữ | Tắt đèn và còi |

Mỗi phép so sánh chỉ áp dụng khi đại lượng tương ứng hợp lệ. Khi khung có mục tiêu quá 220 ms, cự ly hết hiệu lực. Nếu mất mục tiêu, HOLD có thể giữ mức vàng hoặc đỏ trong khoảng dưới 300 ms kể từ khung cảnh báo cuối. OLED có thể hiển thị cự ly cũ dưới nhãn D last trong 5 giây. Cự ly lưu không tham gia quyết định mới.

## Cài đặt và chạy

1. Cài VS Code và [PlatformIO IDE](https://docs.platformio.org/en/latest/integration/ide/vscode.html). Mở thư mục chứa [platformio.ini](platformio.ini) rồi mở terminal của PlatformIO. Có thể dùng [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) nếu chạy bằng dòng lệnh.
2. Tải mã và biên dịch trong môi trường duy nhất `local`. Lần đầu cần Internet để PlatformIO tải nền tảng ESP32, U8g2 và PubSubClient.

```powershell
git clone https://github.com/vanha2005/esp32-radar-ld2451.git
Set-Location esp32-radar-ld2451
pio run -e local
```

3. Có thể chạy tại chỗ với cấu hình mẫu trống. Để bật mạng, cấu hình Blynk theo mục tiếp theo trước khi nạp.
4. Kết nối ESP32 bằng cáp USB dữ liệu. Xem danh sách cổng và thay COM10 bằng cổng thực tế. Đóng cửa sổ đang giữ cổng trước khi nạp.

```powershell
pio device list
pio run -e local -t upload --upload-port COM10
pio device monitor --port COM10 --baud 115200
```

### Wi-Fi và Blynk

Tạo Template và Device trong [Blynk.Console](https://blynk.cloud/). Dùng Wi-Fi 2,4 GHz có Internet. Chạy lệnh sau tại thư mục gốc để tạo cấu hình riêng nếu chưa có.

```powershell
if (-not (Test-Path include/blynk_secrets.h)) {
    Copy-Item include/blynk_secrets.example.h include/blynk_secrets.h
}
```

Điền `WIFI_SSID`, `WIFI_PASSWORD`, `BLYNK_HOST` và `BLYNK_AUTH_TOKEN` trong bản sao cục bộ. Host là tên máy chủ theo vùng của thiết bị, không kèm giao thức hay đường dẫn. Giữ nguyên [tệp mẫu](include/blynk_secrets.example.h). Không đưa thông tin đăng nhập vào Git hoặc ảnh minh chứng.

| Virtual Pin | Tên Datastream | Kiểu và đơn vị |
|---|---|---|
| V0 | Status | String |
| V1 | Level | Integer, 0–3 |
| V2 | Distance | Integer, m |
| V3 | Speed | Double, km/h của xe gắn radar |
| V4 | Dsafe | Double, m |
| V5 | TTC | Double, s |
| V6 | RadarCount | Integer, số mục tiêu trước lọc |
| V7 | FilteredCount | Integer, số mục tiêu sau lọc |
| V8 | Vrel | Integer, km/h tương đối |

Đặt đúng tên kênh, bao gồm chữ hoa và chữ thường. Các kênh số V2–V8 dùng −1 khi giá trị không khả dụng. V5 trong ảnh cấu hình có giới hạn 180 s, trong khi công thức có thể cho tới 360 s. Khi tạo kênh mới có thể chọn miền −1 đến 360 s.

[Tác vụ mạng](src/telemetry.cpp) sử dụng MQTT/TLS cổng 8883 sau khi đồng bộ giờ. Bản tin gộp chín trường được gửi cách nhau tối thiểu 2 giây khi thay đổi, nhắc sau khoảng 60 giây khi giữ nguyên. Hàng đợi giữ mẫu gần nhất nên có thể bỏ qua biến động ngắn. Xem [hướng dẫn vận hành](HUONG_DAN.md) để phân biệt trạng thái radar và GPS.

## Kiểm thử và kết quả

Trên Windows, cài Python 3 và Zig 0.13.0, đưa `zig` vào PATH. Tại thư mục gốc, chạy

```powershell
py report_do_an_nganh/nguon/kiem_tra.py
```

Chương trình biên dịch C++11 trong thư mục tạm, chạy [kiểm thử bộ đọc](tests/measurements.cpp) và đối chiếu hai bảng CSV. Không cần bo ESP32 hoặc tài khoản Blynk cho bước này.

- [15 ca phân loại](report_do_an_nganh/nguon/check.csv) có đầu vào định trước đều khớp mức kỳ vọng. Khi đảo thứ tự hai mục tiêu, chương trình vẫn chọn mục tiêu cách 15 m có TTC 1,5 s thay vì mục tiêu cách 9 m.
- [Kiểm thử chức năng](report_do_an_nganh/nguon/functional.csv) gồm 10 lần gọi với luồng UART mô phỏng, 33 mốc lệnh GPIO và hai thứ tự mục tiêu. Các mốc này không đo độ trễ vật lý.
- Trong các lượt quan sát, nguyên mẫu ghi nhận mục tiêu tiến gần. Khi mục tiêu đi xa, đèn chỉ thị trên mô-đun radar không đổi, OLED và Serial Monitor không hiện dữ liệu tương ứng. Nguyên nhân chưa được xác định.
- Video chạy xe ghi nhận ba màu đèn ở các thời điểm khác nhau. Hai video Blynk là các phiên riêng. Các bản ghi không cho phép xác định sai số cự ly, độ trễ đầu cuối hay tỷ lệ mất gói.

Các mốc phản hồi ≤ 15 ms, hoạt động liên tục ≥ 6 giờ và mất gói < 3% là chỉ tiêu thiết kế chưa được xác nhận bằng phép đo đối chứng. Mức CLEAR chỉ mô tả điều kiện thuật toán tại thời điểm đánh giá.

## Cấu trúc dự án

| Đường dẫn | Nội dung |
|---|---|
| [src/main.cpp](src/main.cpp) | Khởi tạo, đọc cảm biến, xử lý đầu ra, OLED và Serial |
| [src/telemetry.cpp](src/telemetry.cpp) | Wi-Fi, thời gian, MQTT/TLS và Blynk |
| [include/](include/) | Cấu hình chân, giao thức, thuật toán, khai báo và tệp mẫu |
| [tests/](tests/) | Kiểm thử C++ trên máy tính |
| [report_do_an_nganh/](report_do_an_nganh/) | Báo cáo, ảnh và ba video thực nghiệm |
| [report_do_an_nganh/nguon/](report_do_an_nganh/nguon/) | Mã kiểm thử bổ sung, dữ liệu CSV và công cụ xuất tài liệu |
| [dashboard/](dashboard/) | Tài liệu Node-RED tham khảo. Firmware kết nối trực tiếp Blynk |
