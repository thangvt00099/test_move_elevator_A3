#include "Net.h"

#include <cstring>

#include "config.h"
#include "Log.h"
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/event_groups.h"

#include "esp_mac.h"
#include "esp_wifi.h"
#if ROBOT_LINK_ETHERNET
#include "esp_eth.h"
#include "esp_eth_mac_esp.h"
#endif

namespace
{
    EventGroupHandle_t g_events;
    constexpr EventBits_t BIT_GOT_IP = BIT0;
    char g_ip[16] = "";
    esp_netif_t *g_netif = nullptr;

    void onGotIp(void *, esp_event_base_t, int32_t, void *data)
    {
        auto *e = static_cast<ip_event_got_ip_t *>(data);
        std::snprintf(g_ip, sizeof(g_ip), IPSTR, IP2STR(&e->ip_info.ip));
        logf("Mạng: có IP %s (gateway " IPSTR ")", g_ip, IP2STR(&e->ip_info.gw));
        xEventGroupSetBits(g_events, BIT_GOT_IP);
    }

    void lost()
    {
        if (xEventGroupGetBits(g_events) & BIT_GOT_IP)
            logf("Mạng: mất kết nối");
        xEventGroupClearBits(g_events, BIT_GOT_IP);
        g_ip[0] = 0;
    }

#if ROBOT_LINK_ETHERNET
    esp_eth_handle_t g_eth = nullptr;

    void onEth(void *, esp_event_base_t, int32_t id, void *)
    {
        switch (id)
        {
        case ETHERNET_EVENT_CONNECTED:
            logf("Ethernet: đã có link (cáp cắm, PHY bắt tay xong)");
            break;
        case ETHERNET_EVENT_DISCONNECTED:
            logf("Ethernet: mất link (rút cáp?)");
            lost();
            break;
        default:
            break;
        }
    }

    bool startEthernet()
    {
#if ETH_CLOCK_FROM_OSC
        // IO0 là chân chọn chế độ boot: bộ dao động phải TẮT lúc khởi động (IO2 thấp),
        // chỉ bật sau khi ESP32 đã chạy firmware.
        gpio_reset_pin(gpio_num_t(PIN_ETH_EN_OSC));
        gpio_set_direction(gpio_num_t(PIN_ETH_EN_OSC), GPIO_MODE_OUTPUT);
        gpio_set_level(gpio_num_t(PIN_ETH_EN_OSC), ETH_OSC_EN_LEVEL);
        sleepMs(20);
#endif
        eth_mac_config_t mac_cfg = ETH_MAC_DEFAULT_CONFIG();
        eth_esp32_emac_config_t emac_cfg = ETH_ESP32_EMAC_DEFAULT_CONFIG();
        emac_cfg.smi_gpio.mdc_num = PIN_ETH_MDC; // mặc định là IO23 nhưng IO23 là DIO0 của LoRa
        emac_cfg.smi_gpio.mdio_num = PIN_ETH_MDIO;
#if ETH_CLOCK_FROM_OSC
        emac_cfg.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
        emac_cfg.clock_config.rmii.clock_gpio = PIN_ETH_CLK_IN;
#else
        emac_cfg.clock_config.rmii.clock_mode = EMAC_CLK_OUT;
        emac_cfg.clock_config.rmii.clock_gpio = PIN_ETH_CLK_OUT;
#endif
        esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&emac_cfg, &mac_cfg);

        eth_phy_config_t phy_cfg = ETH_PHY_DEFAULT_CONFIG();
        phy_cfg.phy_addr = ETH_PHY_ADDR;
        phy_cfg.reset_gpio_num = -1;                            // board không nối chân reset PHY
        esp_eth_phy_t *phy = esp_eth_phy_new_generic(&phy_cfg); // DP83848 theo chuẩn IEEE 802.3
        if (!mac || !phy)
        {
            logf("Ethernet: không tạo được MAC/PHY");
            return false;
        }
        esp_eth_config_t cfg = ETH_DEFAULT_CONFIG(mac, phy);
        esp_err_t err = esp_eth_driver_install(&cfg, &g_eth);
        if (err != ESP_OK)
        {
            logf("Ethernet: lỗi cài driver (%s) – EMAC không có xung 50 MHz. Thử đổi ETH_CLOCK_FROM_OSC "
                 "(1 ↔ 0) hoặc ETH_OSC_EN_LEVEL (1 ↔ 0) trong config.h",
                 esp_err_to_name(err));
            return false;
        }
        esp_netif_config_t ncfg = ESP_NETIF_DEFAULT_ETH();
        g_netif = esp_netif_new(&ncfg);
        esp_netif_attach(g_netif, esp_eth_new_netif_glue(g_eth));
#if !ETH_USE_DHCP
        esp_netif_dhcpc_stop(g_netif);
        esp_netif_ip_info_t info{};
        esp_netif_str_to_ip4(ETH_STATIC_IP, &info.ip);
        esp_netif_str_to_ip4(ETH_STATIC_MASK, &info.netmask);
        esp_netif_str_to_ip4(ETH_STATIC_GW, &info.gw);
        esp_netif_set_ip_info(g_netif, &info);
        std::snprintf(g_ip, sizeof(g_ip), "%s", ETH_STATIC_IP);
        logf("Ethernet: IP tĩnh %s", ETH_STATIC_IP);
#endif
        esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, onEth, nullptr);
        esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, onGotIp, nullptr);
        err = esp_eth_start(g_eth);
        if (err != ESP_OK)
        {
            logf("Ethernet: không khởi động được (%s)", esp_err_to_name(err));
            return false;
        }
#if !ETH_USE_DHCP
        xEventGroupSetBits(g_events, BIT_GOT_IP);
#endif
        logf("Ethernet: đã khởi động (DP83848, MDC IO%d, MDIO IO%d, clock %s)", PIN_ETH_MDC, PIN_ETH_MDIO,
             ETH_CLOCK_FROM_OSC ? "vào IO0 từ OSC1" : "ra IO17");
        return true;
    }
#endif

    // ---------------- WiFi phát cho web điều khiển (SoftAP) ----------------
    void onAp(void *, esp_event_base_t, int32_t id, void *data)
    {
        if (id == WIFI_EVENT_AP_STACONNECTED)
        {
            auto *e = static_cast<wifi_event_ap_staconnected_t *>(data);
            logf("WiFi phát: có máy vào (" MACSTR ")", MAC2STR(e->mac));
        }
        else if (id == WIFI_EVENT_AP_STADISCONNECTED)
        {
            auto *e = static_cast<wifi_event_ap_stadisconnected_t *>(data);
            logf("WiFi phát: máy rời (" MACSTR ")", MAC2STR(e->mac));
        }
    }

    // Tạo netif + cấu hình AP (gọi sau esp_wifi_init, trước esp_wifi_start)
    void configAp()
    {
        esp_netif_create_default_wifi_ap();
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STACONNECTED, onAp, nullptr);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STADISCONNECTED, onAp, nullptr);
        wifi_config_t ac{};
        std::strncpy(reinterpret_cast<char *>(ac.ap.ssid), WEB_AP_SSID, sizeof(ac.ap.ssid));
        ac.ap.ssid_len = std::strlen(WEB_AP_SSID);
        std::strncpy(reinterpret_cast<char *>(ac.ap.password), WEB_AP_PASS, sizeof(ac.ap.password));
        ac.ap.channel = WEB_AP_CHANNEL;
        ac.ap.max_connection = 4;
        ac.ap.authmode = std::strlen(WEB_AP_PASS) >= 8 ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
        esp_wifi_set_config(WIFI_IF_AP, &ac);
    }

    void logAp()
    {
        logf("WiFi phát: '%s' (%s) – mở http://192.168.4.1", WEB_AP_SSID,
             std::strlen(WEB_AP_PASS) >= 8 ? "có mật khẩu" : "KHÔNG mật khẩu – mật khẩu phải >= 8 ký tự");
    }

#if ROBOT_LINK_ETHERNET
    // ---- ESP32 bắt WiFi phát của robot để web điều khiển chung mạng với robot ----
    char g_web_ip[16] = "";
    bool g_sta_warned = false;

    void onStaEvent(void *, esp_event_base_t, int32_t id, void *data)
    {
        if (id == WIFI_EVENT_STA_START)
            esp_wifi_connect();
        else if (id == WIFI_EVENT_STA_CONNECTED)
            g_sta_warned = false;
        else if (id == WIFI_EVENT_STA_DISCONNECTED)
        {
            auto *e = static_cast<wifi_event_sta_disconnected_t *>(data);
            if (g_web_ip[0] || !g_sta_warned)
                logf("WiFi robot '%s': mất / chưa kết nối được (lý do %d) – tự thử lại", WIFI_SSID, e->reason);
            g_sta_warned = true;
            g_web_ip[0] = 0;
            esp_wifi_connect(); // tự nối lại
        }
    }

    void onStaGotIp(void *, esp_event_base_t, int32_t, void *data)
    {
        auto *e = static_cast<ip_event_got_ip_t *>(data);
        std::snprintf(g_web_ip, sizeof(g_web_ip), IPSTR, IP2STR(&e->ip_info.ip));
        logf("Web điều khiển trên WiFi robot '%s': http://%s", WIFI_SSID, g_web_ip);
    }

    void configSta()
    {
        esp_netif_t *sta = esp_netif_create_default_wifi_sta();
        if (std::strlen(WEB_STA_IP))
        {
            esp_netif_dhcpc_stop(sta);
            esp_netif_ip_info_t info{};
            esp_netif_str_to_ip4(WEB_STA_IP, &info.ip);
            esp_netif_str_to_ip4(WEB_STA_MASK, &info.netmask);
            if (std::strlen(WEB_STA_GW))
                esp_netif_str_to_ip4(WEB_STA_GW, &info.gw);
            esp_netif_set_ip_info(sta, &info);
        }
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_START, onStaEvent, nullptr);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, onStaEvent, nullptr);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, onStaEvent, nullptr);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onStaGotIp, nullptr);
        wifi_config_t wc{};
        std::strncpy(reinterpret_cast<char *>(wc.sta.ssid), WIFI_SSID, sizeof(wc.sta.ssid));
        std::strncpy(reinterpret_cast<char *>(wc.sta.password), WIFI_PASS, sizeof(wc.sta.password));
        esp_wifi_set_config(WIFI_IF_STA, &wc);
    }

    // WiFi bên cạnh Ethernet: phát A3-ESP32 (WEB_AP_ENABLE) và / hoặc bắt WiFi robot (WEB_STA_ENABLE)
    bool startWebWifi()
    {
        wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
        if (esp_wifi_init(&init) != ESP_OK)
        {
            logf("WiFi: không khởi tạo được");
            return false;
        }
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        esp_wifi_set_mode(WEB_AP_ENABLE && WEB_STA_ENABLE ? WIFI_MODE_APSTA : WEB_STA_ENABLE ? WIFI_MODE_STA : WIFI_MODE_AP);
        if (WEB_STA_ENABLE)
            configSta();
        if (WEB_AP_ENABLE)
            configAp();
        esp_wifi_set_ps(WIFI_PS_NONE);
        if (esp_wifi_start() != ESP_OK)
        {
            logf("WiFi: không bật được");
            return false;
        }
        if (WEB_STA_ENABLE)
            logf("WiFi robot: đang kết nối '%s' để mở web điều khiển trong mạng robot", WIFI_SSID);
        if (WEB_AP_ENABLE)
            logAp();
        return true;
    }
#else
    void onWifi(void *, esp_event_base_t, int32_t id, void *)
    {
        if (id == WIFI_EVENT_STA_START)
        {
            esp_wifi_connect();
        }
        else if (id == WIFI_EVENT_STA_DISCONNECTED)
        {
            lost();
            sleepMs(1000);
            esp_wifi_connect(); // tự nối lại
        }
    }

    bool startWifi()
    {
        g_netif = esp_netif_create_default_wifi_sta();
        wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
        if (esp_wifi_init(&init) != ESP_OK)
            return false;
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onWifi, nullptr);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onGotIp, nullptr);
        wifi_config_t wc{};
        std::strncpy(reinterpret_cast<char *>(wc.sta.ssid), WIFI_SSID, sizeof(wc.sta.ssid));
        std::strncpy(reinterpret_cast<char *>(wc.sta.password), WIFI_PASS, sizeof(wc.sta.password));
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        esp_wifi_set_mode(WEB_AP_ENABLE ? WIFI_MODE_APSTA : WIFI_MODE_STA);
        esp_wifi_set_config(WIFI_IF_STA, &wc);
        if (WEB_AP_ENABLE)
            configAp();
        esp_wifi_set_ps(WIFI_PS_NONE); // tắt tiết kiệm điện để phản hồi nhanh
        esp_wifi_start();
        logf("WiFi: đang kết nối '%s'", WIFI_SSID);
        if (WEB_AP_ENABLE)
            logAp();
        return true;
    }
#endif
} // namespace

namespace Net
{
    bool start()
    {
        g_events = xEventGroupCreate();
        esp_netif_init();
        esp_event_loop_create_default();
#if ROBOT_LINK_ETHERNET
        bool ok = startEthernet();
        if (WEB_AP_ENABLE || WEB_STA_ENABLE)
            startWebWifi(); // web vẫn chạy được dù Ethernet lỗi – để xem log
        return ok;
#else
        return startWifi();
#endif
    }

    bool waitUp(int timeout_ms)
    {
        return xEventGroupWaitBits(g_events, BIT_GOT_IP, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms)) & BIT_GOT_IP;
    }

    bool isUp() { return xEventGroupGetBits(g_events) & BIT_GOT_IP; }
    const char *ip() { return g_ip; }
    const char *linkName() { return ROBOT_LINK_ETHERNET ? "Ethernet" : "WiFi"; }
#if ROBOT_LINK_ETHERNET
    const char *webIp() { return g_web_ip; }
#else
    const char *webIp() { return g_ip; } // ESP32 đã ở trong mạng WiFi robot
#endif
} // namespace Net
