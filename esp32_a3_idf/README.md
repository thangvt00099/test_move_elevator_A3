# ESP32 robot A3 – điều khiển robot đi thang máy

Firmware C++ (ESP-IDF 6.1, PlatformIO) cho board **Robot_H2_Camera_AI_V2.0** (ESP32-WROOM + LoRa RA-02 + Ethernet DP83848).
Một firmware làm cả ba việc:

```
ESP32 ──Ethernet (hoặc WiFi robot khi thử)──▶ API robot :29876     (RobotApi)
ESP32 ──LoRa 433 MHz──▶ module A trong cabin thang máy             (Lift)
ESP32: điều phối chuyến tầng A → tầng B                            (Trip)
```

Logic chuyến đi lấy từ `test_elevator.py` (đã chạy thật). API robot xem `../API_du_an.md`, giao thức LoRa theo tài liệu *1.6 Robot A3 – Module gọi thang máy*.

## Cấu trúc

| File | Việc |
|---|---|
| `src/config.h` | **Mọi cấu hình**: chọn Ethernet/WiFi, IP robot, tài khoản, lift_id, bảng tầng ↔ bản đồ ↔ plan, chân GPIO |
| `src/Net.cpp` | Ethernet DP83848 (RMII, MDC IO5, MDIO IO18, clock IO0/IO17) hoặc WiFi phát của robot |
| `src/RobotApi.cpp` | Đăng nhập/token, GET/POST/PUT, đọc log robot, `planIssued`, `quit`, đổi bản đồ, `initPoint` |
| `src/Lift.cpp` | Driver SX1278 + giao thức module A: gói 8 byte, sid, gửi lại 3 lần, trạng thái/lỗi thang, giữ cửa |
| `src/Trip.cpp` | Task điều phối: nhận lệnh, xử lý lỗi |
| `src/TripRun.cpp` | Chuyến thang máy và lộ trình đầy đủ |
| `src/TripRobot.cpp` | Chạy plan, chặn về sạc, đổi bản đồ, định vị |
| `src/TripLift.cpp` | Gọi thang, giữ / nhả thang |
| `src/TripScript.cpp` | Chạy kịch bản ghép khối |
| `src/RobotPose.cpp` | Đọc vị trí robot qua WebSocket |
| `src/Console.cpp` | Lệnh gõ qua Serial Monitor (và hàng đợi lệnh chung cho web) |
| `src/Web.cpp` | WiFi phát `A3-ESP32` + web điều khiển http://192.168.4.1 |
| `src/Scripts.cpp` | Kịch bản ghép khối: lưu NVS, kiểm tra, phân tích khối |
| `src/WebUi.h` | Giao diện web (1 trang: Tổng quan, Lộ trình, Thang máy, Robot, Log) |
| `src/Log.cpp` | Log Serial + bộ đệm 60 dòng cho web |

## Luồng 1 chuyến (`trip <src> <dst>`)

| Bước | Thang (LoRa) | Robot (API) |
|---|---|---|
| 0 | ping | đăng nhập, kiểm tra robot không chạy plan |
| 1 | gọi tầng src → chờ *tầng src, đứng yên, cửa MỞ* → bắt đầu giữ cửa | |
| 2 | giữ cửa (gửi mở cửa mỗi 5 s) | `planIssued` EL_IN → chờ 4040 → `quit` tới khi 5004 |
| 3 | thôi giữ, đóng cửa, gọi tầng dst → chờ *tầng dst, cửa MỞ* → giữ cửa | |
| 4 | giữ cửa | `PUT robotMap` → chờ tự định vị, không được thì `initPoint` (thử 8 vị trí) |
| 5 | giữ cửa | `planIssued` EL_OUT → chờ 4040 → `quit` tới khi 5004 |
| 6 | thôi giữ, đóng cửa | |

Lỗi ở bất kỳ bước nào:
- Đang gọi thang (bước 1, 3) mà thang không phản hồi, từ chối, báo lỗi (SE3-…, AE…) hoặc mất tín hiệu: ESP32 **gọi lại**, quá `LIFT_ARRIVE_TIMEOUT_S` (180 s) mà thang chưa tới và mở cửa mới tính là lỗi.
- Lỗi dừng chuyến gồm: hết giờ gọi thang, ping thang không được ở bước 0, robot 6001/3003/5020, plan quá giờ, đổi bản đồ / định vị thất bại.
- ESP32 gửi `quit(autoReturn=false)` để dừng robot.
- Nếu lỗi xảy ra **lúc robot đang đi qua cửa** (bước 2 hoặc 5), ESP32 **vẫn giữ cửa mở**. Người vận hành kiểm tra robot rồi gõ `release`.

## Cần điền trước khi chạy chuyến

Trước khi biên dịch, chép `src/secrets.example.h` thành `src/secrets.h` rồi điền tên/mật khẩu WiFi và mật khẩu robot (`secrets.h` không đưa lên git).

**Bảng bản đồ / tầng và lộ trình sửa trên web, mục ⚙ Cấu hình** – lưu trong bộ nhớ ESP32, bấm *Lưu* là dùng ngay, không cần nạp lại code. Nút 📍 ở mỗi dòng lấy toạ độ cabin từ robot (điểm cuối plan xoay, không có thì điểm đầu plan ra). `DEFAULT_FLOORS[]` / `DEFAULT_ROUTES[]` trong `config.h` chỉ là bảng mặc định, dùng khi chưa lưu gì trên web hoặc khi bấm *Về mặc định*. Quét lại bản đồ thì gốc toạ độ thường đổi → phải lấy lại x, y, hướng cabin dù giữ nguyên tên.

Trong `src/config.h`:

1. `lift_floor` của từng bản đồ trong `DEFAULT_FLOORS[]`: số tầng gửi cho thang (`FLOOR_UNSET` = chưa điền, `trip` bị chặn).

   Bảng tầng ghi **tên bản đồ** và **tên plan** đúng như trên web robot, ví dụ `{"Sanh_A10", 1, "EL_IN", "EL_OUT", "Xoay", -0.62f, -0.03f, -179.0f}`.
   - `plan_turn` (`"Xoay"`): chạy ngay sau `EL_IN`, cửa vẫn được giữ, để robot **quay mặt ra cửa thang**. Mặt ra cửa thì laser nhìn thấy sảnh qua cửa mở, robot cách xa vách cabin hơn → định vị trong thang dễ thành công, ít báo "vị trí không an toàn" (mã 108). `""` = không xoay.
   - `x, y, yaw`: vị trí robot trong cabin **lúc định vị trên bản đồ này**, hướng phải đúng hướng thật (đã xoay → mặt ra cửa). Lấy bằng điểm cuối plan `Xoay` của chính bản đồ đó. Sai hướng 180° là định vị thất bại.
   - Kịch bản ghép khối: thêm khối "Chạy plan `Xoay`" ngay sau khối "Chạy plan `EL_IN`" (cùng bản đồ) để khối "Định vị tại cabin" khớp hướng. Firmware tự tra `mapId`/`planId` khi khởi động (lệnh `floors`) và trước mỗi chuyến. Vẽ lại bản đồ hay plan mà giữ nguyên tên thì không phải sửa gì. Nếu tên sai, log sẽ in danh sách tên robot đang có.
2. `LIFT_ID`: lift_id của module A. Đang để 1 theo ví dụ trong tài liệu, cần hỏi lại bên thang máy.
3. Khi chuyển sang Ethernet:
   - `ROBOT_LINK_ETHERNET 1`;
   - `ROBOT_HOST` = IP robot trên cổng LAN;
   - `ETH_USE_DHCP` hoặc IP tĩnh;
   - `ETH_CLOCK_FROM_OSC` = 1 nếu board lắp R2, 0 nếu lắp R1.

   **Board hiện tại (21/12/2026) chạy được với `ETH_CLOCK_FROM_OSC 0`** (ESP32 phát xung trên IO17, tức board lắp R1); robot ở `192.168.1.102`, ESP32 IP tĩnh `192.168.1.50`.

   **Nên lắp R2.** Lắp R1 (ESP32 tự phát xung 50 MHz) thì Ethernet không ổn định khi bật WiFi cùng lúc (errata ESP32). Sau này WiFi còn dùng để nối Router.

Bảng mặc định hiện có `12A` (tầng thang 13) và `Tang 14` (tầng thang 14, **chưa thử** – kiểm tra số tầng bên thang); toạ độ cabin đọc từ robot ngày 28/12/2026.

## Nạp và xem log

Cắm cáp Type-C (cổng nạp qua chip CP2102), rồi chạy:

```bash
cd ~/A3_Cleaning/esp32_a3_idf
```

```bash
pio run -t upload -t monitor
```

- Không thấy cổng `/dev/ttyUSB0`: đổi sang cáp có truyền dữ liệu.
- Báo `Failed to connect`: giữ nút BOOT, bấm EN rồi thả BOOT, sau đó nạp lại.

## Thử từng phần (nên làm theo thứ tự)

| # | Làm | Gõ | Đạt khi |
|---|---|---|---|
| 1 | Để `ROBOT_LINK_ETHERNET 0`, robot bật WiFi | `status` | Có IP, "Đăng nhập robot OK", đúng tên bản đồ |
| 2 | Chạy 1 plan trên web robot | (tự in) | Thấy `robot [4040] …`, `[5012] …` |
| 3 | Bật module A trong thang | `status` | "Thang 1: tầng …, cửa …", RSSI |
| 4 | | `ping` | `ping → OK` |
| 5 | Có người đứng ở thang | `call <tầng>`, `open`, `close` | Thang chạy đúng, trả OK |
| 5b | Có người đứng ở thang | `goithang <tầng>`, chờ, rồi `nhathang` | `✔ Thang ĐANG GIỮ CỬA`, cửa mở liên tục; sau `nhathang` cửa đóng |
| 6 | Đứng trong cabin, cửa đóng | `status`, `ping` | Vẫn nghe được thang (sóng xuyên được cabin) |
| 7 | Điền `lift_floor`, có người trông | `trip 0 1` | In `✔ CHUYẾN XONG` |
| 8 | Cắm Ethernet, `ROBOT_LINK_ETHERNET 1`, nạp lại | `status` | "Ethernet: đã có link", có IP, đăng nhập OK |

## Lệnh Serial

```
status | floors (kiểm tra tên bản đồ/plan) | routes | route <tên> | trip <src> <dst> | stop | release | hold
goithang <tầng> | nhathang                         (thang từng bước, robot không chạy)
ping | call <tầng> | open | close | clear          (thang, 1 lệnh lẻ)
maps | plans [bản đồ] | switch <bản đồ> | locate [x y °] | run <plan>   (robot, gọi API thủ công)
quit | charge | login | log on|off                                     (robot)
reboot | help
```

### Web điều khiển qua WiFi của ESP32

Khi module nằm kín trong robot, không cắm USB được, thì điều khiển bằng web:

1. Laptop hoặc điện thoại bắt WiFi **`A3-ESP32`**, mật khẩu `a3robot2026` (đổi: `#define WEB_AP_PASS "..."` trong `secrets.h`).
2. Mở **http://192.168.4.1**.

Cách khác, không cần đổi WiFi: ESP32 cũng bắt **WiFi phát của robot** (`WIFI_SSID` trong `secrets.h`, bật bằng `WEB_STA_ENABLE 1` trong `config.h`).
Laptop bắt WiFi robot rồi mở `http://<IP ESP32 trên WiFi robot>`. IP in ở log Serial (`Web điều khiển trên WiFi robot: http://…`)
và ở sidebar web (dòng *WiFi robot*). Muốn IP cố định thì điền `WEB_STA_IP` / `WEB_STA_GW` trong `config.h`.
Robot vẫn được điều khiển qua Ethernet; WiFi robot phải là 2.4 GHz.

Giao diện một trang: sidebar bên trái trên máy tính, thanh tab dưới đáy trên điện thoại. Có chế độ sáng / tối.

| Mục | Có gì |
|---|---|
| 🏠 Tổng quan | Mạng robot, thang (tầng, cửa, sóng), cửa có đang giữ không, việc đang chạy + tiến độ. Chạy nhanh kịch bản đã lưu và lộ trình cố định (mục Cấu hình). Log gần đây |
| 🧩 Lộ trình | Ghép khối kiểu Scratch (xem bên dưới) |
| 🛗 Thang máy | Số tầng lớn, cửa, chuyển động, RSSI, gói cuối, lỗi/cảnh báo gần đây. Nút gọi theo tầng trong mục Cấu hình, gọi tầng khác, nhả, ping, mở, đóng, giữ, thôi giữ, xoá lệnh gọi |
| 🤖 Robot | Bản đồ và plan trên robot (bấm "Tải từ robot"): đổi bản đồ, chạy plan. Dừng nhiệm vụ, về sạc, định vị cabin / toạ độ |
| ⚙ Cấu hình | Bảng bản đồ ↔ tầng thang ↔ plan vào / ra / xoay ↔ toạ độ cabin, và lộ trình cố định. Lưu trên ESP32, không cần nạp lại code |
| 📜 Log | Log đầy đủ, ô lọc, ô gõ lệnh như Serial |

Thanh trên cùng luôn có: việc đang chạy, **⏯ Tiếp tục** (khi kịch bản chờ) và **■ DỪNG** (gửi `stop`, chạy ngay cả khi đang có lệnh khác).

ESP32 vẫn điều khiển robot qua **Ethernet**; WiFi chỉ dùng cho laptop. Tắt bằng `WEB_AP_ENABLE 0` trong `config.h`.

> ⚠ Board lắp R1: bật WiFi cùng Ethernet có thể làm Ethernet chập chờn (errata ESP32). Nếu log hay báo `Ethernet: mất link` thì đặt `WEB_AP_ENABLE 0` và báo lại.
> Công suất WiFi đang hạ xuống 10 dBm (`CONFIG_ESP_PHY_MAX_WIFI_TX_POWER` trong `sdkconfig.defaults`, để tránh brownout khi cấp nguồn USB). Nếu sóng yếu khi robot đóng vỏ, có thể tăng lên khi đã có nguồn 5V đủ dòng.

### Ghép khối (kiểu Scratch) – mục 🧩 Lộ trình (http://192.168.4.1/#blocks)

Tạo lộ trình bằng cách ghép khối, **không cần sửa code hay nạp lại**. Mở từ menu, mục 🧩 Lộ trình (đường dẫn cũ `/blocks` vẫn dùng được).

- **Thêm khối:** kéo khối từ bảng trái vào kịch bản, hoặc bấm vào khối để thêm vào cuối.
- **Sửa:** điền tên plan / bản đồ / số tầng ngay trên khối. Bấm "↻ Tải map/plan từ robot" để có gợi ý tên (ESP32 sẽ đăng nhập robot → web Allytool bị đăng xuất).
- **Đổi thứ tự / xoá:** kéo khối lên xuống, nút ↑ ↓ ⧉ ✕, hoặc kéo khối thả về bảng trái để xoá.
- **Lưu:** "💾 Lưu vào ESP32" (tối đa 8 kịch bản, 64 khối mỗi kịch bản, lưu trong NVS – khởi động lại không mất). "⬇ Xuất file" / "⬆ Nhập file" để sao lưu JSON.
- **Chạy:** "▶ Chạy" cả kịch bản, hoặc "⏭ Chạy từng khối" – xong mỗi khối dừng chờ "⏯ Tiếp tục". Trên mỗi khối có thêm **▶** (chạy riêng khối đó) và **⏭** (chạy từ khối đó tới hết, từng khối) để thử một bước giữa lộ trình; ESP32 vẫn kiểm tra bản đồ / plan tính từ bản đồ robot đang ở.
- **Kết quả cũ:** chỉ hiện kết quả của việc chạy sau khi mở trang. Bấm ■ DỪNG, bấm vào thông báo kết quả (✕) hoặc tải lại trang là ẩn. Khối đang chạy sáng vàng, khối xong có ✓, khối lỗi viền đỏ. ■ DỪNG để dừng.

| Nhóm | Khối | Làm gì |
|---|---|---|
| 🤖 Robot | Chạy plan [tên] trên bản đồ [map] | Xong tự hủy về sạc. Ô bản đồ để trống = bản đồ lúc đó (web hiện gợi ý "(tự)"). Có ghi bản đồ thì ESP32 kiểm tra robot đúng bản đồ đó mới chạy |
| | Về sạc · Dừng nhiệm vụ robot | `task/action type=3` · `task/quit` |
| 🗺 Bản đồ | Đổi bản đồ [tên] | Đổi map, chờ robot tự định vị |
| | Định vị tại cabin · Định vị x y hướng | Vị trí cabin trong mục Cấu hình (thử 8 vị trí lệch) · toạ độ tự chọn |
| 🛗 Thang | Gọi thang tới tầng [n] | Ping → gọi → chờ đúng tầng, đứng yên, cửa mở → giữ cửa. Đang giữ cửa tầng khác thì tự thôi giữ trước |
| | Nhả thang | Thôi giữ + đóng cửa |
| | Ping · Giữ cửa · Thôi giữ · Mở · Đóng | Lệnh lẻ |
| ⏱ Điều khiển | Chờ [n] giây · Chờ bấm Tiếp tục · Ghi log | |

**Khi soạn** (sau khi bấm "↻ Tải tên map/plan"), web lần theo bản đồ qua các khối "Đổi bản đồ": ô plan chỉ gợi ý plan của đúng bản đồ, và báo đỏ ngay trên khối nếu plan không có trên bản đồ đó hoặc ghi bản đồ khác với bản đồ robot đang ở (thiếu / sai thứ tự khối Đổi bản đồ).

**Trước khi chạy**, ESP32 kiểm tra cả kịch bản: bản đồ trong khối "Đổi bản đồ" và plan trong khối "Chạy plan" (theo bản đồ tại vị trí khối đó) phải có trên robot. Sai thì báo khối nào sai, robot chưa di chuyển.

**Khi lỗi:** robot `quit`. Nếu lỗi lúc đang chạy plan mà cửa thang đang được giữ (robot có thể đang ở giữa cửa) thì **vẫn giữ cửa** – kiểm tra robot rồi bấm "Thôi giữ" / "Nhả thang".

Serial: `kichban` (danh sách), `kichban <tên>`, `tungkhoi <tên>`, `tiep`.

### Hai chiều qua tầng 13 (mỗi bản đồ chỉ có 1 điểm mốc)

Tầng 13 dùng hai bản đồ: `12A_CHARGE` (có trạm sạc) chỉ để **vào** thang, `12A` chỉ để **ra** thang. Ví dụ này dùng bảng bản đồ khai báo trên web (không phải bảng mặc định trong `config.h`). Trong bảng, ô `""` nghĩa là bản đồ đó không dùng cho bước này; `floors` bỏ qua, `trip` / `route` báo rõ nếu chọn sai chiều.

**Đi xuống 13 → 1** (kịch bản ghép khối):

1. Chạy plan `PLAN_WAIT` trên `12A_CHARGE`
2. Gọi thang tới tầng 13
3. Chạy plan `EL_IN` trên `12A_CHARGE`
4. Chạy plan `Xoay` trên `12A_CHARGE` (mặt ra cửa)
5. Nhả thang → Gọi thang tới tầng 1
6. Đổi bản đồ `Sanh_A10` → Định vị tại cabin → Chờ 5 giây
7. Chạy plan `EL_OUT` trên `Sanh_A10` → Nhả thang

**Đi lên 1 → 13**:

1. (Robot đứng trước cửa thang tầng 1) Gọi thang tới tầng 1
2. Chạy plan `EL_IN` trên `Sanh_A10` → Chạy plan `Xoay` trên `Sanh_A10`
3. Nhả thang → Gọi thang tới tầng 13
4. Đổi bản đồ `12A` → Định vị tại cabin → Chờ 5 giây
5. Chạy plan `EL_OUT` trên `12A` → Nhả thang
6. Chạy plan `GO_HOME` trên `12A` (tới gần trạm sạc)
7. Đổi bản đồ `12A_CHARGE` (robot tự định vị theo trạm sạc; nếu không được thì thêm khối "Định vị x y hướng" tại chỗ `GO_HOME` dừng)

Một lộ trình `route` làm được bước 1–6; bước 7 cần kịch bản ghép khối.

### Lộ trình đầy đủ (`route`)

Một lệnh chạy cả quy trình: **plan tới cửa thang → đi thang (như `trip`) → plan ở tầng đích**. Khai báo trên web (mục ⚙ Cấu hình); bảng mặc định là `DEFAULT_ROUTES[]` trong `config.h`:

```cpp
inline constexpr RouteCfg DEFAULT_ROUTES[] = {
    // tên        src  plan_before   dst  plan_after
    {"12A_14",    0,   "PLAN_WAIT",  1,   "PLAN_1"},
    {"14_12A_P1", 1,   "PLAN_WAIT",  0,   "PLAN_1"},
    {"14_12A_P2", 1,   "PLAN_WAIT",  0,   "PLAN_2"},
};
```

- `src`, `dst`: chỉ số tầng trong bảng bản đồ (0 = dòng đầu).
- `plan_before`: plan trên bản đồ `src`, đưa robot từ chỗ đang đứng tới trước cửa thang. `""` = bỏ qua, robot phải đứng sẵn trước cửa thang.
- `plan_after`: plan trên bản đồ `dst`, chạy sau khi ra khỏi thang. `""` = bỏ qua, robot dừng ngay ngoài cửa thang.
- Robot phải đang ở bản đồ `src`, nếu không lệnh dừng và báo cần `switch`.

| Lệnh | Làm gì |
|---|---|
| `routes` | In danh sách lộ trình |
| `route 12A_14` | Chạy lộ trình. Kết thúc in `✔ LỘ TRÌNH '12A_14' XONG`. Gõ `stop` để dừng |

### Thử thang từng bước

Chỉ gửi LoRa, **không gửi gì cho robot**. Đây là bước 1 và bước 6 của `trip`, tách ra để thử riêng.

| Lệnh | Làm gì | Kết thúc khi |
|---|---|---|
| `goithang 3` | `ping` → gọi tầng 3 → chờ thang **đứng ở tầng 3, cửa mở** → **giữ cửa** (gửi mở cửa mỗi 5 s) | In `✔ Thang ĐANG GIỮ CỬA`. Lỗi (từ chối, TIMEOUT, mất sóng, quá 180 s, lỗi AE/SE) thì thôi giữ cửa |
| `nhathang` | Thôi giữ cửa → gửi đóng cửa | Thang trả OK cho lệnh đóng |

- `goithang` chạy nền, đang chờ thang thì gõ `stop` để dừng (không `quit` robot).
- Số tầng là **số tầng thật của thang** (giống `call`), không phải chỉ số trong `floors`.
- Khác với `call`: `call` chỉ gửi lệnh và báo thang có nhận hay không, không chờ thang tới.

### Gọi API robot thủ công

| Lệnh | API | Robot di chuyển? |
|---|---|---|
| `maps` | `GET /map/maps`, `GET /map/robotMap` | Không |
| `plans` / `plans Building A10_1` | `GET /map/plans` | Không |
| `switch Building A10_1` | `PUT /robot/robotMap`, rồi chờ log 9012 / 3001 | Không. Robot tự định vị lại |
| `locate` | `POST /robot/initPoint` tại vị trí cabin trong `config.h` (thử 8 vị trí lệch) | Không |
| `locate 2.89 0.10 177` | `POST /robot/initPoint` tại toạ độ tự chọn | Không |
| `run EL_OUT` | `POST /task/planIssued`, chờ 4040, `quit` tới khi 5004 | **Có** |
| `quit` / `charge` | `GET /task/quit?autoReturn=false` / `GET /task/action?type=3` | `charge`: **có** |

- Tên bản đồ hay plan có dấu cách thì gõ nguyên văn, không cần ngoặc.
- `switch`, `locate`, `run` chạy nền. Đang chạy thì gõ `stop` để dừng (robot sẽ `quit`).

## Dùng cùng ESP32 neofleet (gateway MQTT)

Khi robot do **ESP32 neofleet** điều khiển (nhận order từ server qua MQTT), ESP32 này chỉ làm phần thang:

```text
Server neofleet ──MQTT──► ESP32 neofleet ──HTTP──► Robot A3
                               └──────HTTP──────► ESP32 thang (board này) ──LoRa──► thang máy
```

1. Bật chế độ **Chỉ thang**: web → ⚙ Cấu hình → *Ai điều khiển robot* → *Chỉ thang*, hoặc lệnh Serial `chithang on`.
   Lưu trong bộ nhớ ESP32. Ở chế độ này ESP32 **không gọi API robot nào, kể cả đăng nhập**, nên không đá phiên của neofleet.
   Lệnh robot (chuyến, lộ trình, plan, đổi bản đồ, định vị, kịch bản có khối robot) bị từ chối; lệnh thang chạy bình thường.
2. Cho board bắt WiFi robot (`WEB_STA_ENABLE 1`) và đặt **IP cố định** (`WEB_STA_IP`, `WEB_STA_GW` trong `config.h`) để IP không đổi.
3. Trên ESP32 neofleet: `set lift_host <IP board này>` rồi `reboot`.

Neofleet dùng đúng API thang hiện có: `GET /api/state` (đọc `lift.floor`, `lift.door == "MỞ"`, `hold`, `active`, `jobSeq`, `lastOk`),
`POST /api/cmd` với `goithang <tầng>`, `nhathang`, `stop`, và `GET /api/log?since=0` để lấy dòng `✘ DỪNG ở bước …` cuối cùng khi lỗi
(`since=0` trả các dòng log **mới nhất**). Không bấm nút thang trên web này trong lúc neofleet đang chạy order.

## Một tài khoản robot – ESP32 và web dùng chung

Robot chỉ có tài khoản `admin` và chỉ giữ **một phiên**. Bên nào đăng nhập sau thì bên kia bị đăng xuất; API của bên bị đá trả mã **505**.

- **ESP32 lúc rảnh** (chỉ in log robot): khi bị đá thì **nhường phiên**, ngừng đọc log, không đăng nhập lại. Web dùng bình thường.
- **ESP32 có lệnh** (`maps`, `switch`, `run`, `trip`…): tự đăng nhập lại. Lúc này web bị đăng xuất.
- **ESP32 khởi động hoặc nạp lại code:** đăng nhập ngay, nên web bị đăng xuất.
- **Không đăng nhập web khi robot đang chạy chuyến thang máy.** ESP32 sẽ tự đăng nhập lại được, nhưng sẽ bị trễ và hai bên đá nhau liên tục. Theo dõi chuyến qua log Serial.

## Ghi chú

- Build bằng `pio run`. Đã chạy thử trên board.
- **Driver SX1278 viết lại theo tài liệu**, không dùng code `module_caller` vì máy này không có. Nếu `ping` không có phản hồi, đối chiếu thanh ghi với `module_caller`.
- **DP83848 dùng driver PHY chung (IEEE 802.3)** của ESP-IDF 6, tự dò địa chỉ PHY.
- **Tần số FreeRTOS** đặt 1000 Hz. **Bảng phân vùng OTA** giữ như cũ.

# Build đầy đủ
~/.platformio/penv/bin/pio run -t upload -t monitor --upload-port /dev/ttyUSB0 --monitor-port /dev/ttyUSB0