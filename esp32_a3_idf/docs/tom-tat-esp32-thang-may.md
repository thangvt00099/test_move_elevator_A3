# Lịch sử làm việc: ESP32 thang máy – Robot A3 (tới 24/12/2026)

Lịch sử chat đầy đủ (đã che mật khẩu): [lich-su-chat-esp32-thang-may.md](lich-su-chat-esp32-thang-may.md). Bản xuất gốc: `~/Downloads/session-export-1798086792640.zip`.

## Hệ thống

- ESP32 thang (board Robot_H2_Camera_AI_V2.0: ESP32-WROOM + LoRa RA-02 433 MHz + Ethernet DP83848), firmware `esp32_a3_idf/`, ESP-IDF 6.1 qua PlatformIO.
- Robot A3: LAN `192.168.1.102:29876` (ESP32 dùng `192.168.1.50`), WiFi robot `202626CNA022D0007`, robot = `10.42.0.1`. Allytool web cổng 32769.
- Robot chỉ có **1 tài khoản, 1 phiên**: đăng nhập chỗ này đá chỗ kia (code 505).
- Ethernet chỉ chạy khi ESP32 tự phát xung 50 MHz ra IO17 (R1). Errata ESP32: xung RMII ra + WiFi có thể chập chờn. Chỉ cấp nguồn USB thì sụt áp khi bật WiFi.

## Các commit trên nhánh `esp32_a3_idf` (chưa push)

| Commit | Nội dung |
| --- | --- |
| dc8c9ca | Giao diện web mới: sáng/tối, thanh tab điện thoại |
| 43bec9c | ESP32 bắt WiFi robot (STA) để mở web; lệnh lẻ không dồn hàng chờ (thử lại nhanh, DỪNG xoá hàng chờ, bỏ bấm trùng) |
| 9320d1d | Mục **Cấu hình** trên web: bản đồ ↔ tầng ↔ plan ↔ toạ độ cabin, lộ trình cố định; lưu NVS, không cần nạp lại code; nút lấy toạ độ cabin từ điểm cuối plan |
| 588f6e6 | Chế độ **Chỉ thang** (web hoặc `chithang on`): không gọi API robot để chạy cùng ESP32 neofleet; `/api/log?since=0` trả dòng mới nhất |

## Tài liệu đã làm

- API thang máy qua ESP32 (Claude Docs): https://claude.ai/artifact/RrMgHHJXaVDz2ZXga1SbQU – bảng method / endpoint / mô tả / body / response.

## Neofleet

- Gói `~/Downloads/neofleet-gateway-2026-12-24`: ESP32 gateway nhận order MQTT, điều khiển robot, gọi ESP32 thang qua `/api/state`, `/api/cmd` (`goithang N`, `nhathang`, `stop`), `/api/log`. Đã đối chiếu: khớp API hiện có.
- Đã thêm `chay-tren-laptop.sh` (chạy server test trên laptop ở WiFi robot) và sửa `server/run.py` in đúng IP WiFi robot.
- Gói gửi laptop khác: `~/Downloads/neofleet-server-laptop-2026-12-24.zip` (không có `server/data`, không mật khẩu/token).
- Web server test: tài khoản `admin`, mật khẩu tự sinh trong `server/data/config.json`.

## Lỗi 5030 (khe cửa thang bị coi là vùng dễ rơi)

PLAN_WAIT cách cửa ≥ 1 m; qua khe thẳng, vuông góc, không dừng/xoay trên ngưỡng; Xoay cách cửa ≥ 40 cm trong cabin; thử vùng Slope rồi Automatic Gate; không dùng Drop Zone / Forbidden; hỏi hãng tắt TOF theo vùng.

## Đang dở (24/12/2026)

- Nạp firmware mới vào board trên robot: **chưa có mạng (Ethernet / WiFi), log chưa có "Đăng nhập OK"**.
  Từ laptop ở WiFi robot: robot `10.42.0.1` trả lời; **không thấy WiFi `A3-ESP32`** và không có ESP32 nào trả lời `/api/state` → ESP32 chưa chạy được WiFi (nguồn / khởi động lại liên tục / crash). Cần log Serial.
  Nghi phạm: bản này lần đầu bật APSTA (phát + bắt WiFi robot) cùng Ethernet xung ra IO17.
- Chưa thử trên phần cứng thật: chế độ STA, mục Cấu hình, chế độ Chỉ thang, chuyến thang với neofleet.
