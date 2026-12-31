#include "Lift.h"

#include <cstdio>
#include <cstring>
#include <mutex>

#include "config.h"
#include "Log.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace
{

    // ===================== SX1278 (LoRa mode) =====================
    // Thông số phải giống hệt module A: 433 MHz, SF10, BW125, CR4/8, header tường minh, CRC bật,
    // preamble 12, sync word 0xF3, 20 dBm PA_BOOST.
    enum : uint8_t
    {
        REG_FIFO = 0x00,
        REG_OP_MODE = 0x01,
        REG_FRF_MSB = 0x06,
        REG_FRF_MID = 0x07,
        REG_FRF_LSB = 0x08,
        REG_PA_CONFIG = 0x09,
        REG_OCP = 0x0B,
        REG_LNA = 0x0C,
        REG_FIFO_ADDR_PTR = 0x0D,
        REG_FIFO_TX_BASE = 0x0E,
        REG_FIFO_RX_BASE = 0x0F,
        REG_FIFO_RX_CURRENT = 0x10,
        REG_IRQ_FLAGS = 0x12,
        REG_RX_NB_BYTES = 0x13,
        REG_MODEM_STAT = 0x18,
        REG_PKT_SNR = 0x19,
        REG_PKT_RSSI = 0x1A,
        REG_MODEM_CONFIG1 = 0x1D,
        REG_MODEM_CONFIG2 = 0x1E,
        REG_PREAMBLE_MSB = 0x20,
        REG_PREAMBLE_LSB = 0x21,
        REG_PAYLOAD_LENGTH = 0x22,
        REG_MODEM_CONFIG3 = 0x26,
        REG_SYNC_WORD = 0x39,
        REG_DIO_MAPPING1 = 0x40,
        REG_VERSION = 0x42,
        REG_PA_DAC = 0x4D,
    };
    enum : uint8_t
    {
        MODE_LORA = 0x80,
        MODE_SLEEP = 0x00,
        MODE_STDBY = 0x01,
        MODE_TX = 0x03,
        MODE_RX_CONT = 0x05,
        IRQ_RX_DONE = 0x40,
        IRQ_CRC_ERR = 0x20,
        IRQ_TX_DONE = 0x08,
    };

    constexpr int PKT_LEN = 8;

    class Sx1278
    {
    public:
        bool begin()
        {
            spi_bus_config_t bus{};
            bus.mosi_io_num = PIN_LORA_MOSI;
            bus.miso_io_num = PIN_LORA_MISO;
            bus.sclk_io_num = PIN_LORA_SCK;
            bus.quadwp_io_num = -1;
            bus.quadhd_io_num = -1;
            bus.max_transfer_sz = 64;
            if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED) != ESP_OK)
                return false;
            spi_device_interface_config_t dev{};
            dev.clock_speed_hz = 8 * 1000 * 1000;
            dev.mode = 0;
            dev.spics_io_num = PIN_LORA_NSS;
            dev.queue_size = 1;
            if (spi_bus_add_device(SPI2_HOST, &dev, &dev_) != ESP_OK)
                return false;

            // Board không nối chân RESET → reset mềm: về sleep rồi cấu hình lại toàn bộ
            uint8_t ver = read(REG_VERSION);
            if (ver != 0x12)
            {
                logf("LoRa: không thấy SX1278 (RegVersion = 0x%02X, cần 0x12) – kiểm tra dây SPI", ver);
                return false;
            }
            write(REG_OP_MODE, MODE_SLEEP); // phải ở sleep mới chuyển sang LoRa
            sleepMs(10);
            write(REG_OP_MODE, MODE_LORA | MODE_SLEEP);
            sleepMs(10);
            // 433,000 MHz: Frf = f * 2^19 / 32 MHz = 0x6C4000
            write(REG_FRF_MSB, 0x6C);
            write(REG_FRF_MID, 0x40);
            write(REG_FRF_LSB, 0x00);
            write(REG_PA_CONFIG, 0x8F); // PA_BOOST, 20 dBm (cùng PA_DAC)
            write(REG_PA_DAC, 0x87);
            write(REG_OCP, 0x32);           // giới hạn dòng 140 mA
            write(REG_LNA, 0x23);           // LNA gain max, boost
            write(REG_MODEM_CONFIG1, 0x78); // BW125, CR4/8, explicit header
            write(REG_MODEM_CONFIG2, 0xA4); // SF10, CRC bật
            write(REG_MODEM_CONFIG3, 0x04); // AGC tự động
            write(REG_PREAMBLE_MSB, 0x00);
            write(REG_PREAMBLE_LSB, 0x0C); // 12 symbol
            write(REG_SYNC_WORD, 0xF3);
            write(REG_FIFO_TX_BASE, 0x00);
            write(REG_FIFO_RX_BASE, 0x00);
            write(REG_OP_MODE, MODE_LORA | MODE_STDBY);
            startRx();
            return true;
        }

        void startRx()
        {
            write(REG_DIO_MAPPING1, 0x00); // DIO0 = RxDone
            write(REG_IRQ_FLAGS, 0xFF);
            write(REG_FIFO_ADDR_PTR, 0x00);
            write(REG_OP_MODE, MODE_LORA | MODE_RX_CONT);
        }

        // Đọc gói nếu có. Trả độ dài (0 = không có gói, -1 = lỗi CRC).
        int receive(uint8_t *buf, int max, int &rssi)
        {
            uint8_t irq = read(REG_IRQ_FLAGS);
            if (!(irq & IRQ_RX_DONE))
                return 0;
            write(REG_IRQ_FLAGS, 0xFF);
            if (irq & IRQ_CRC_ERR)
                return -1;
            int n = read(REG_RX_NB_BYTES);
            write(REG_FIFO_ADDR_PTR, read(REG_FIFO_RX_CURRENT));
            int m = n < max ? n : max;
            readFifo(buf, m);
            rssi = -164 + read(REG_PKT_RSSI); // băng tần thấp (433 MHz)
            return n;
        }

        // Đang có gói trên kênh? (dùng cho listen-before-talk)
        bool channelBusy() { return read(REG_MODEM_STAT) & 0x0B; } // signal detected / synced / header valid

        bool transmit(const uint8_t *data, int n)
        {
            write(REG_OP_MODE, MODE_LORA | MODE_STDBY);
            write(REG_DIO_MAPPING1, 0x40); // DIO0 = TxDone
            write(REG_IRQ_FLAGS, 0xFF);
            write(REG_FIFO_ADDR_PTR, 0x00);
            writeFifo(data, n);
            write(REG_PAYLOAD_LENGTH, uint8_t(n));
            write(REG_OP_MODE, MODE_LORA | MODE_TX);
            int64_t t0 = nowMs();
            bool ok = false;
            while (nowMs() - t0 < 1500)
            { // gói 8 byte ~330 ms
                if (read(REG_IRQ_FLAGS) & IRQ_TX_DONE)
                {
                    ok = true;
                    break;
                }
                sleepMs(5);
            }
            startRx();
            return ok;
        }

    private:
        uint8_t read(uint8_t reg)
        {
            spi_transaction_t t{};
            t.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;
            t.length = 16;
            t.tx_data[0] = reg & 0x7F;
            spi_device_polling_transmit(dev_, &t);
            return t.rx_data[1];
        }
        void write(uint8_t reg, uint8_t v)
        {
            spi_transaction_t t{};
            t.flags = SPI_TRANS_USE_TXDATA;
            t.length = 16;
            t.tx_data[0] = reg | 0x80;
            t.tx_data[1] = v;
            spi_device_polling_transmit(dev_, &t);
        }
        void readFifo(uint8_t *buf, int n)
        {
            uint8_t tx[1 + 32] = {REG_FIFO};
            uint8_t rx[1 + 32] = {};
            n = n > 32 ? 32 : n;
            spi_transaction_t t{};
            t.length = 8 * (n + 1);
            t.tx_buffer = tx;
            t.rx_buffer = rx;
            spi_device_polling_transmit(dev_, &t);
            std::memcpy(buf, rx + 1, n);
        }
        void writeFifo(const uint8_t *data, int n)
        {
            uint8_t tx[1 + 32] = {uint8_t(REG_FIFO | 0x80)};
            n = n > 32 ? 32 : n;
            std::memcpy(tx + 1, data, n);
            spi_transaction_t t{};
            t.length = 8 * (n + 1);
            t.tx_buffer = tx;
            spi_device_polling_transmit(dev_, &t);
        }

        spi_device_handle_t dev_ = nullptr;
    };

    // ===================== Giao thức module A v3 =====================
    constexpr uint16_t HDR_REQUEST = 0x0000;
    constexpr uint16_t HDR_STATUS = 0xFFFF;
    constexpr uint16_t HDR_ERROR = 0xAAAA;

    constexpr int SEND_MAX = 3;         // gửi tối đa 3 lần cùng sid
    constexpr int SEND_GAP_MS = 2500;   // cách nhau 2,5 s
    constexpr int FINAL_WAIT_MS = 4000; // sau lần cuối chờ thêm 4 s → TIMEOUT

    Sx1278 g_radio;
    bool g_radio_ok = false;
    uint16_t g_robot_id = 0;
    TaskHandle_t g_task = nullptr;
    std::mutex g_mx;              // bảo vệ status/lỗi
    SemaphoreHandle_t g_cmd_lock; // mỗi lúc chỉ 1 lệnh từ bên ngoài
    QueueHandle_t g_cmd_q;        // int8_t param
    QueueHandle_t g_result_q;     // LiftResult

    LiftStatus g_status;
    constexpr int ERR_N = 8;
    LiftError g_errors[ERR_N] = {};
    int g_err_pos = 0;
    volatile bool g_hold_door = false;

    struct Active
    {
        bool on = false;
        bool external = false; // true = có task đang chờ kết quả
        int8_t param = 0;
        uint16_t sid = 0;
        int sends = 0;
        int64_t next_send = 0;
        int64_t deadline = 0;
    } g_act;

    void IRAM_ATTR onDio0(void *)
    {
        BaseType_t woken = pdFALSE;
        if (g_task)
            vTaskNotifyGiveFromISR(g_task, &woken);
        portYIELD_FROM_ISR(woken);
    }

    uint16_t newSid()
    {
        for (;;)
        {
            uint16_t s = uint16_t(esp_random());
            if (s != HDR_REQUEST && s != HDR_STATUS && s != HDR_ERROR)
                return s;
        }
    }

    void led(int pin, int on) { gpio_set_level(gpio_num_t(pin), on); }

    void sendRequest()
    {
        uint8_t p[PKT_LEN] = {0x00, 0x00, uint8_t(g_act.sid >> 8), uint8_t(g_act.sid), uint8_t(LIFT_ID),
                              uint8_t(g_robot_id >> 8), uint8_t(g_robot_id), uint8_t(g_act.param)};
        // listen-before-talk: chờ kênh rảnh tối đa 800 ms, rồi chờ ngẫu nhiên 0–40 ms
        int64_t t0 = nowMs();
        while (g_radio.channelBusy() && nowMs() - t0 < 800)
            sleepMs(10);
        sleepMs(esp_random() % 41);
        led(PIN_LED_TX, 0);
        bool ok = g_radio.transmit(p, PKT_LEN);
        led(PIN_LED_TX, 1);
        g_act.sends++;
        char pb[24];
        logf("  LoRa → thang %d: %s, sid %04X (lần %d/%d)%s", LIFT_ID, Lift::paramText(g_act.param, pb, sizeof(pb)),
             g_act.sid, g_act.sends, SEND_MAX, ok ? "" : " – PHÁT LỖI (không có TxDone)");
        if (g_act.sends < SEND_MAX)
            g_act.next_send = nowMs() + SEND_GAP_MS;
        else
            g_act.deadline = nowMs() + FINAL_WAIT_MS;
    }

    void finish(LiftResult r)
    {
        char pb[24];
        if (!g_act.external || r != LiftResult::OK)
            logf("  Thang %d: %s → %s", LIFT_ID, Lift::paramText(g_act.param, pb, sizeof(pb)), Lift::resultText(r));
        if (g_act.external)
            xQueueSend(g_result_q, &r, 0);
        g_act.on = false;
        led(PIN_LED_TX, 0);
    }

    void handlePacket(const uint8_t *p, int rssi)
    {
        uint16_t hdr = uint16_t(p[0] << 8 | p[1]);
        uint8_t lift = p[4];
        if (lift != LIFT_ID || hdr == HDR_REQUEST)
            return; // thang khác, hoặc lệnh của robot khác
        int64_t now = nowMs();
        std::lock_guard<std::mutex> g(g_mx);
        g_status.heard_ms = now;
        g_status.rssi = rssi;
        if (hdr == HDR_STATUS)
        {
            bool changed = !g_status.valid || g_status.floor != int8_t(p[5]) || g_status.motion != p[6] ||
                           g_status.door != p[7];
            g_status.valid = true;
            g_status.floor = int8_t(p[5]);
            g_status.motion = p[6];
            g_status.door = p[7];
            g_status.status_ms = now;
            if (changed)
                logf("  Thang %d: tầng %d, %s, cửa %s (RSSI %d)", LIFT_ID, g_status.floor,
                     Lift::motionText(g_status.motion), Lift::doorText(g_status.door), rssi);
        }
        else if (hdr == HDR_ERROR)
        {
            static const char LEVEL[] = "?EWI";
            uint8_t lvl = p[6] >> 4;
            LiftError &e = g_errors[g_err_pos];
            std::snprintf(e.code, sizeof(e.code), "%c%c%u-%02u", char(p[5]), lvl <= 3 ? LEVEL[lvl] : '?',
                          unsigned(p[6] & 0x0F), unsigned(p[7]));
            e.at_ms = now;
            g_err_pos = (g_err_pos + 1) % ERR_N;
            // Cùng 1 lỗi chỉ ghi log 1 lần/phút (vd SE3-04 lặp mỗi 10 s làm trôi hết log chuyến đi)
            static char last_code[sizeof(e.code)] = "";
            static int64_t last_log = 0;
            if (std::strcmp(last_code, e.code) != 0 || now - last_log > 60000)
            {
                logf("  Thang %d báo %s: %s", LIFT_ID, e.code, Lift::errorText(e.code));
                std::snprintf(last_code, sizeof(last_code), "%s", e.code);
                last_log = now;
            }
        }
        else if (g_act.on && hdr == g_act.sid)
        { // phản hồi: header = sid của yêu cầu
            uint16_t rid = uint16_t(p[5] << 8 | p[6]);
            if (rid == g_robot_id)
                finish(p[7] == 1 ? LiftResult::OK : LiftResult::REJECTED);
        }
    }

    void liftTask(void *)
    {
        int64_t last_hold = 0;
        for (;;)
        {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20));
            // 1. nhận gói
            uint8_t buf[32];
            int rssi = 0;
            int n = g_radio.receive(buf, sizeof(buf), rssi);
            if (n == PKT_LEN)
            {
                led(PIN_LED_RX, 1);
                handlePacket(buf, rssi);
                led(PIN_LED_RX, 0);
            }
            else if (n > 0)
            {
                logf("  LoRa: gói lạ %d byte (RSSI %d)", n, rssi);
            }
            int64_t now = nowMs();
            // 2. lệnh đang chạy
            if (g_act.on)
            {
                if (g_act.sends < SEND_MAX && now >= g_act.next_send)
                    sendRequest();
                else if (g_act.sends >= SEND_MAX && now >= g_act.deadline)
                    finish(LiftResult::TIMEOUT);
                continue;
            }
            // 3. lệnh mới từ task khác
            int8_t param;
            if (xQueueReceive(g_cmd_q, &param, 0) == pdTRUE)
            {
                g_act = Active{true, true, param, newSid(), 0, now, 0};
                led(PIN_LED_TX, 1);
                continue;
            }
            // 4. giữ cửa: tự gửi lệnh mở cửa định kỳ (không ai chờ kết quả)
            if (g_hold_door && now - last_hold >= DOOR_HOLD_PERIOD_S * 1000LL)
            {
                last_hold = now;
                g_act = Active{true, false, LIFT_CMD_OPEN, newSid(), 0, now, 0};
            }
        }
    }
} // namespace

namespace Lift
{
    bool begin()
    {
        for (int pin : {PIN_LED_RX, PIN_LED_TX})
        {
            gpio_reset_pin(gpio_num_t(pin));
            gpio_set_direction(gpio_num_t(pin), GPIO_MODE_OUTPUT);
            gpio_set_level(gpio_num_t(pin), 0);
        }
        uint8_t mac[6];
        esp_efuse_mac_get_default(mac);
        g_robot_id = LORA_ROBOT_ID ? uint16_t(LORA_ROBOT_ID) : uint16_t(mac[4] << 8 | mac[5]);
        g_cmd_lock = xSemaphoreCreateMutex();
        g_cmd_q = xQueueCreate(1, sizeof(int8_t));
        g_result_q = xQueueCreate(1, sizeof(LiftResult));

        g_radio_ok = g_radio.begin();
        if (!g_radio_ok)
            return false;
        gpio_config_t io{};
        io.pin_bit_mask = 1ULL << PIN_LORA_DIO0;
        io.mode = GPIO_MODE_INPUT;
        io.intr_type = GPIO_INTR_POSEDGE;
        gpio_config(&io);
        gpio_install_isr_service(0);
        gpio_isr_handler_add(gpio_num_t(PIN_LORA_DIO0), onDio0, nullptr);
        xTaskCreate(liftTask, "lift", 4096, nullptr, 6, &g_task);
        logf("LoRa: SX1278 sẵn sàng, 433 MHz SF10 BW125 CR4/8, sync 0xF3. Robot ID 0x%04X, lift_id %d", g_robot_id,
             LIFT_ID);
        return true;
    }

    bool radioOk() { return g_radio_ok; }
    uint16_t robotId() { return g_robot_id; }

    LiftResult command(int8_t param)
    {
        if (!g_radio_ok)
            return LiftResult::NO_RADIO;
        if (xSemaphoreTake(g_cmd_lock, pdMS_TO_TICKS(15000)) != pdTRUE)
            return LiftResult::BUSY;
        LiftResult r = LiftResult::TIMEOUT;
        xQueueReset(g_result_q);
        xQueueSend(g_cmd_q, &param, portMAX_DELAY);
        // chờ lệnh giữ cửa đang chạy (nếu có) + 3 lần gửi + 4 s
        if (xQueueReceive(g_result_q, &r, pdMS_TO_TICKS(30000)) != pdTRUE)
            r = LiftResult::TIMEOUT;
        xSemaphoreGive(g_cmd_lock);
        return r;
    }

    const char *resultText(LiftResult r)
    {
        switch (r)
        {
        case LiftResult::OK:
            return "OK";
        case LiftResult::REJECTED:
            return "TỪ CHỐI";
        case LiftResult::TIMEOUT:
            return "TIMEOUT (không có phản hồi)";
        case LiftResult::NO_RADIO:
            return "LoRa chưa sẵn sàng";
        case LiftResult::BUSY:
            return "đang bận lệnh khác";
        }
        return "?";
    }

    const char *paramText(int8_t p, char *buf, int n)
    {
        switch (p)
        {
        case LIFT_CMD_CLOSE:
            return "đóng cửa";
        case LIFT_CMD_OPEN:
            return "mở cửa";
        case LIFT_CMD_PING:
            return "ping";
        case LIFT_CMD_CLEAR:
            return "xoá lệnh gọi";
        default:
            std::snprintf(buf, n, "gọi tầng %d", p);
            return buf;
        }
    }

    LiftStatus status()
    {
        std::lock_guard<std::mutex> g(g_mx);
        return g_status;
    }

    bool alive()
    {
        std::lock_guard<std::mutex> g(g_mx);
        return g_status.heard_ms && nowMs() - g_status.heard_ms < LIFT_LOST_S * 1000LL;
    }

    void holdDoor(bool on)
    {
        if (on != g_hold_door)
            logf("  %s giữ cửa thang", on ? "Bắt đầu" : "Thôi");
        g_hold_door = on;
    }
    bool holdingDoor() { return g_hold_door; }

    int errorsSince(int64_t since, LiftError *out, int max)
    {
        std::lock_guard<std::mutex> g(g_mx);
        int n = 0;
        for (int i = 1; i <= ERR_N && n < max; i++)
        {
            const LiftError &e = g_errors[(g_err_pos - i + ERR_N) % ERR_N];
            if (e.code[0] && e.at_ms > since)
                out[n++] = e;
        }
        return n;
    }

    const char *errorText(const char *c)
    {
        static const struct
        {
            const char *code;
            const char *text;
        } T[] = {
            {"AE1-01", "Module B không phản hồi RS232, lệnh không được thực hiện"},
            {"AE1-02", "Lỗi gói LoRa"},
            {"AE1-03", "Lỗi gói RS232"},
            {"AE2-01", "Mất tín hiệu cảm biến tầng 1"},
            {"AE2-02", "Mất tín hiệu cảm biến tầng 2"},
            {"AE2-03", "Mất tín hiệu cảm biến cửa"},
            {"AE2-04", "Mất tín hiệu cảm biến tầng tham chiếu"},
            {"AE3-01", "Lưu cấu hình thất bại"},
            {"AE3-02", "Cập nhật OTA thất bại"},
            {"AE3-03", "Yêu cầu LoRa không hợp lệ"},
            {"AE3-04", "Thang không dừng đúng tầng đích"},
            {"AE3-05", "Cửa không mở sau khi nhấn nút"},
            {"AE3-06", "Cửa không mở sau lệnh mở (quá 5 s)"},
            {"AE3-07", "Cửa không đóng sau lệnh đóng (quá 5 s)"},
            {"AW1-01", "Tín hiệu yếu"},
            {"AW3-01", "Module A vừa khởi động"},
            {"AW3-02", "Gọi tầng ngược chiều thang đang chạy"},
            {"AW3-03", "Lâu không đồng bộ tầng"},
            {"AW3-04", "Không tới tầng đích kịp thời"},
            {"AW3-05", "Cửa mở quá lâu (quá 3 phút)"},
            {"AI3-01", "Đã tới tầng đích"},
            {"BE1-01", "Module B: lỗi gói RS232"},
            {"BE2-01", "Module B: lỗi thanh ghi HC595"},
            {"BE2-02", "Module B: lỗi nút bấm"},
            {"BE3-01", "Module B: lưu cấu hình thất bại"},
            {"BE3-02", "Module B: OTA thất bại"},
            {"BE3-03", "Module B: yêu cầu RS232 không hợp lệ"},
            {"SE3-01", "Thang ngừng phục vụ (bảo trì, khoá)"},
            {"SE3-02", "Thang quá tải"},
            {"SE3-03", "Camera AI: thang đầy hoặc bị chặn"},
            {"SE3-04", "Camera AI: mất tín hiệu camera"},
            {"SI3-01", "Camera AI: cabin bình thường, còn chỗ"},
            {"SW3-01", "Thang đông, ít chỗ"},
        };
        for (auto &t : T)
            if (std::strcmp(t.code, c) == 0)
                return t.text;
        return "Mã chưa có trong bảng";
    }

    const char *motionText(uint8_t m)
    {
        return m == MOTION_STOPPED ? "đứng yên" : m == MOTION_UP ? "đang lên"
                                              : m == MOTION_DOWN ? "đang xuống"
                                                                 : "?";
    }
    const char *doorText(uint8_t d)
    {
        return d == DOOR_CLOSED ? "đóng" : d == DOOR_MOVING ? "đang đóng/mở"
                                       : d == DOOR_OPENED   ? "MỞ"
                                                            : "?";
    }

    void printStatus()
    {
        LiftStatus s = status();
        if (!g_radio_ok)
        {
            logf("Thang: LoRa chưa sẵn sàng");
        }
        else if (!s.valid)
        {
            logf("Thang %d: chưa nhận được gói trạng thái nào", LIFT_ID);
        }
        else
        {
            logf("Thang %d: tầng %d, %s, cửa %s – gói cuối %lld ms trước, RSSI %d%s", LIFT_ID, s.floor,
                 motionText(s.motion), doorText(s.door), nowMs() - s.status_ms, s.rssi,
                 alive() ? "" : " (MẤT TÍN HIỆU)");
        }
    }
} // namespace Lift
