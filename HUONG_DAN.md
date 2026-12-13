# ESP32 + radar LD2451

Dự án chỉ có một cấu hình PlatformIO: **local**. Chọn **local → General → Upload** để biên dịch và nạp; mở **Monitor** ở 115200 baud để xem dữ liệu.

| Thiết bị | Nối vào ESP32 |
|---|---|
| LD2451 | TX → GPIO16, RX ← GPIO17 (không bắt buộc), nguồn 5 V, UART 3,3 V |
| GPS | TX → GPIO32, RX ← GPIO33, nguồn theo bo GPS |
| OLED SH1106 I²C 128×64 | SDA → GPIO21, SCL → GPIO22, cấp nguồn phù hợp với module |
| Đèn xanh / vàng / đỏ | GPIO25 / GPIO26 / GPIO27 qua driver nếu tải 12 V |
| Còi | GPIO14 qua driver |

Nối chung GND. Không đưa 5 V hoặc 12 V vào chân tín hiệu ESP32. Nếu dùng tải 12 V, cấp qua nhánh MT3608 và driver tương thích logic 3,3 V. Không cấp ESP32 đồng thời qua USB và một đường 5 V ngoài. Nếu OLED là SSD1306, thay kiểu U8g2 trong [main.cpp](./src/main.cpp) thành U8G2_SSD1306_128X64_NONAME_F_HW_I2C.

- **RADAR OFFLINE**: chưa nhận được khung radar hoặc đã mất luồng. **NO TARGET**: khung hợp lệ nhưng không có mục tiêu. **STALE**: bỏ cự ly cũ.
- GPS mặc định 9600 baud. Nếu 0 Hz, kiểm tra nguồn và TX của GPS; nếu có Hz nhưng chưa có tốc độ, kiểm tra khả năng bắt vệ tinh.
## Đèn và còi theo mức cảnh báo

ESP32 chọn mức cao hơn giữa hai tiêu chí: **khoảng cách** và **thời gian tới va chạm ước tính (TTC)**. D là khoảng cách tới mục tiêu radar hợp lệ. Khi tốc độ GPS của xe mình đạt từ 3 km/h, ngưỡng khoảng cách là `Dsafe = (v / 3,6) × 1 s + 1,5 m`, với `v` tính bằng km/h. TTC tính riêng từ khoảng cách và tốc độ thu hẹp do radar báo, không cần GPS.

| Level (Blynk V1) | Ý nghĩa và điều kiện để đạt mức | Đèn xanh (GPIO25) | Đèn vàng (GPIO26) | Đèn đỏ (GPIO27) | Còi (GPIO14) |
|---|---|---|---|---|---|
| 0 – UNKNOWN | **Chưa đủ dữ liệu để đánh giá.** Không có mục tiêu hợp lệ (trừ lúc HOLD); hoặc có mục tiêu nhưng chưa tính được Dsafe và TTC không kích hoạt cảnh báo (không có TTC hoặc TTC > 3 s). | Tắt | Tắt | Tắt | Tắt |
| 1 – CLEAR | **Đã đo được mục tiêu và còn đủ khoảng cách theo ngưỡng đồ án.** Có Dsafe, D > Dsafe và TTC không kích hoạt cảnh báo (không có TTC hoặc TTC > 3 s). | Sáng liên tục | Tắt | Tắt | Tắt |
| 2 – CAUTION | **Bám gần hoặc đang áp sát.** Không có điều kiện đỏ và ít nhất một điều kiện vàng đúng: 0,6 × Dsafe < D ≤ Dsafe hoặc 1,5 s < TTC ≤ 3 s. | Tắt | Nháy 2 lần/s (250 ms sáng, 250 ms tắt) | Tắt | Bíp 100 ms mỗi giây |
| 3 – DANGER | **Quá gần hoặc thời gian áp sát còn rất ngắn.** Chỉ cần một điều kiện đỏ: D ≤ 0,6 × Dsafe khi có Dsafe, hoặc TTC hợp lệ ≤ 1,5 s. | Tắt | Tắt | Nháy 10 lần/s (50 ms sáng, 50 ms tắt) | Kêu liên tục |

**Khi mất mục tiêu:** nếu vừa ở mức vàng hoặc đỏ, trạng thái `HOLD` giữ mức cảnh báo cũ tối đa 300 ms kể từ lần cảnh báo cuối. Sau đó, nếu vẫn không có mục tiêu hợp lệ, cả ba đèn và còi tắt. Dòng `D last` trên OLED chỉ để đọc lại khoảng cách, không kéo dài cảnh báo.

Nhánh TTC không cần GPS: trên bộ đã thử, mục tiêu tiến gần báo `dir=1` nên cấu hình `APPROACH_RAW=1`. Với mục tiêu qua bộ lọc và tốc độ thu hẹp dương, TTC ≤ 1,5 s nâng mức lên đỏ; 1,5 s < TTC ≤ 3 s nâng lên ít nhất vàng. Không có mục tiêu thì không tính TTC. Đặt `APPROACH_RAW=-1` để tắt nhánh này.

Các đầu ra đang cấu hình mức cao là bật và hoạt động tại xe, không cần Blynk. Xem [logic chọn mức](./include/logic.h), [nhịp đèn và còi](./src/main.cpp) và [cấu hình](./include/settings.h).

## Wi-Fi và dashboard

Vẫn dùng bản **local**. Firmware gửi trực tiếp đến Blynk IoT qua MQTT/TLS; không cần HiveMQ, Node-RED hoặc laptop khi chạy. Nếu chưa điền thông tin mạng, radar, GPS, OLED, đèn và còi vẫn chạy như trước.

1. Vào [Blynk.Console](https://blynk.cloud/), tạo Template (ESP32, WiFi). Trong **Datastreams → New Datastream → Virtual Pin**, tạo các kênh dưới đây. MQTT dùng **Name** (phân biệt hoa/thường), không dùng nhãn widget hay số pin để định tuyến.

   | Pin gợi ý | Name | Kiểu | Khoảng giá trị / ý nghĩa |
   |---|---|---|---|
   | V0 | Status | String | Trạng thái, ví dụ NO TARGET, CAUTION |
   | V1 | Level | Integer | 0 chưa xác định, 1 xanh, 2 vàng, 3 đỏ |
   | V2 | Distance | Double | -1 đến 100 m |
   | V3 | Speed | Double | -1 đến 1000 km/h |
   | V4 | Dsafe | Double | -1 đến 300 m |
   | V5 | TTC | Double | -1 đến 360 s |
   | V6 | RadarCount | Integer | -1 đến 255; tổng số mục tiêu trong khung UART |
   | V7 | FilteredCount | Integer | -1 đến 255; số mục tiêu qua cả ba bộ lọc |
   | V8 | Vrel | Integer | -1 đến 120 km/h; độ lớn tốc độ tương đối của mục tiêu được chọn |

   Nếu template đã tồn tại, thêm V6–V8 và tăng Max của Distance lên 100, TTC lên 360. Trên Serial, radar/filtered là số mục tiêu trước/sau lọc của cùng một khung, không phải số xe tích lũy. Khung không có mục tiêu cho 0/0; khi mất khung hoặc dữ liệu cũ, Serial hiện --/-- và Blynk gửi -1. Giới hạn phần mềm là 100 m, góc ngang ±10° và độ lệch ngang tối đa 1,75 m. Đây không phải cam kết tầm đo thực tế.

   Giá trị **-1** nghĩa là chưa có phép đo (hoặc TTC đang tắt), không phải 0. Thêm Value Display cho Status và các số đo; liên kết widget với đúng Datastream trong Web Dashboard hoặc trong app Blynk IoT. Lưu template.
2. Vào **Devices → New Device → From template**, chọn template vừa tạo. Lấy **Auth Token** của thiết bị và xem **server region** trong Console. Sao chép [blynk_secrets.example.h](./include/blynk_secrets.example.h) thành `include/blynk_secrets.h`. Điền Wi-Fi 2,4 GHz có Internet, Auth Token và **hostname đúng vùng thiết bị** (ví dụ `sgp1.blynk.cloud` nếu Console ghi Singapore). Không điền URL, cổng, hoặc mật khẩu đăng nhập Blynk. Bản cấu hình thật được Git bỏ qua.
3. **PlatformIO → local → Upload → Monitor**. Sau khi có Wi-Fi, đồng bộ giờ và xác thực TLS thành công, Serial báo `Blynk connected`. Mở thiết bị trong app/web; mẫu đầu được gửi khi có kết nối và đã qua 2 giây từ lúc khởi động. Nếu thiết bị online mà widget trống, kiểm tra tên/kiểu Datastream và liên kết widget. Không cần GPS hoặc mục tiêu để thử kết nối.

**Ngân sách Free (một ESP32):** Gửi một JSON lên `batch_ds` cho cả chín kênh. Khi giá trị hiển thị thay đổi, hai lần gửi cách nhau ít nhất 2 giây; nếu không đổi, gửi lại sau 60 giây. Tối đa 1.800 tin đo/giờ khi dữ liệu đổi liên tục. Thử 15 ngày × 2 giờ/ngày: tối đa khoảng 54.000 tin; 3 giờ/ngày: khoảng 81.000 tin. Đây là giới hạn tần suất, không phải bộ đếm tự ngắt theo tháng. Có thể chỉnh BLYNK_MIN_SEND_MS và BLYNK_HEARTBEAT_MS trong [settings.h](./include/settings.h). Quota 100.000 tin/tháng còn được dùng bởi các thiết bị và tác vụ khác trong tài khoản. Dashboard là ảnh chụp trạng thái mới nhất, có thể bỏ qua cảnh báo ngắn giữa hai lần gửi; mất mạng không phát lại lịch sử. OLED, đèn, còi không chờ cloud. Xem [cách Blynk tính tin](https://docs.blynk.io/en/message-usage) và [quy ước batch MQTT](https://docs.blynk.io/en/blynk.cloud-mqtt-api/device-mqtt-api/datastreams).
