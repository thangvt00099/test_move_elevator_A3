#pragma once
// Bảng tầng (FloorCfg) và lộ trình (RouteCfg) đang dùng.
// Lưu trong NVS dạng JSON, sửa trên web (mục Cấu hình) – không cần nạp lại code.
// Chưa lưu gì thì dùng DEFAULT_FLOORS / DEFAULT_ROUTES trong config.h.
//
// JSON: {"floors":[{"name":"Sanh_A10","lift":1,"in":"EL_IN","out":"EL_OUT","turn":"Xoay","x":-0.62,"y":-0.03,"yaw":-179}],
//        "routes":[{"name":"12A_A10","src":"12A_CHARGE","before":"PLAN_WAIT","dst":"Sanh_A10","after":""}]}
// Lộ trình chỉ tầng đi / đến bằng TÊN bản đồ (không phải chỉ số) để thêm / xoá tầng không làm lệch lộ trình.
#include <cstddef>

#include "config.h"

namespace Floors
{
    constexpr int MAX_FLOORS = 10;
    constexpr int MAX_ROUTES = 10;
    constexpr int STORE_MAX = 4000; // byte JSON tối đa lưu trong NVS

    extern FloorCfg list[MAX_FLOORS];
    extern RouteCfg routes[MAX_ROUTES];
    int count();
    int routeCount();
    bool fromStore(); // true = đang dùng cấu hình lưu trên web, false = mặc định config.h

    void begin(); // đọc NVS (gọi sau nvs_flash_init)
    // JSON cấu hình đang dùng
    int toJson(char *out, size_t n);
    // Kiểm tra + lưu + áp dụng ngay. false và err nếu sai. Không gọi khi đang chạy chuyến.
    bool save(const char *json, size_t len, char *err, size_t en);
    // Xoá cấu hình đã lưu, về mặc định config.h
    void reset();
} // namespace Floors
