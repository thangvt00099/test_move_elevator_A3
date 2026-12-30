#pragma once
// Gọi HTTP API của robot (cổng 29876). Tương đương class Robot trong test_elevator.py.
// Mọi hàm đều an toàn khi gọi từ nhiều task (có khoá bên trong).
#include <ArduinoJson.h>

#include <cmath>
#include <cstddef>

#include "config.h" // TASK_MODE, CLEAN_INTENSITY (mặc định của planIssued)

struct RobotMsg
{
    int code;
    char text[96];
};

// Mã trả về của các hàm gọi API:
//   >0  : trường "code" trong JSON robot trả về (200 = OK)
//   <0  : lỗi phía ESP32
constexpr int API_NET_ERR = -1;  // không gửi được / không nhận được phản hồi
constexpr int API_JSON_ERR = -2; // phản hồi không phải JSON
constexpr int API_TOO_BIG = -3;  // phản hồi lớn hơn bộ đệm

inline float yawDeg(JsonVariantConst q) // quaternion {x, y, z, w} → hướng (độ)
{
    float qx = q["x"] | 0.0f, qy = q["y"] | 0.0f;
    float qz = q["z"] | 0.0f, qw = q["w"] | 1.0f;
    return std::atan2(2.0f * (qw * qz + qx * qy), 1.0f - 2.0f * (qy * qy + qz * qz)) * 180.0f / float(M_PI);
}

class RobotApi
{
public:
    bool login();
    bool loggedIn() const { return token_[0] != 0; }

    // Gọi API thô. filter: chỉ giữ trường cần (nên tạo từ baseFilter()).
    int get(const char *path, JsonDocument &out, const JsonDocument *filter = nullptr);
    int post(const char *path, const char *body, JsonDocument &out, const JsonDocument *filter = nullptr);
    int put(const char *path, const char *body, JsonDocument &out, const JsonDocument *filter = nullptr);
    static JsonDocument baseFilter(); // {code, message, generalMessage}

    // Huỷ các lần thử lại đang chờ (lệnh DỪNG). Lệnh / chuyến mới gọi cancel(false) trước khi chạy.
    static void cancel(bool on);
    // Task gọi hàm này (task lệnh lẻ, task web) chỉ thử lại QUICK_RETRY_SECONDS thay vì NET_RETRY_SECONDS.
    static void markQuickTask();

    // ---- API dùng cho chuyến thang máy ----
    bool currentMap(char *map_id, size_t n, char *map_name = nullptr, size_t name_n = 0); // GET /map/robotMap
    // Tra ID theo tên: 1 = thấy, 0 = không có (đã in danh sách có sẵn), <0 = lỗi API
    int findMapId(const char *map_name, char *map_id, size_t n);
    int findPlanId(const char *map_id, const char *plan_name, char *plan_id, size_t n);
    bool listMaps();                     // in danh sách bản đồ (▶ = đang dùng)
    bool listPlans(const char *map_id);  // in danh sách plan của 1 bản đồ
    int running();                                  // 1 đang chạy plan, 0 không, -1 chưa biết
    int quitNoReturn();                             // GET /task/quit?autoReturn=false
    int action(int type);                           // GET /task/action?type=N (0 tiếp, 1 dừng, 3 về sạc)
    // data: 1 true, 0 false, số khác = mã (vd 1146). mode = taskMode (1 chỉ đi … 5), power = cleanIntensity (1/2)
    int planIssued(const char *plan_id, int &data, int mode = TASK_MODE, int power = CLEAN_INTENSITY);
    int switchMap(const char *map_id, char *msg, size_t n);
    // Điểm đầu (first) / điểm cuối của plan (GET /map/planDetail), yaw_deg = nullptr: không cần hướng.
    // Trả số điểm của plan, 0 = plan không có điểm, <0 = lỗi API
    int planPoint(const char *plan_id, bool first, float &x, float &y, float *yaw_deg = nullptr);
    // Vị trí robot từ WebSocket :ROBOT_WS_PORT (ROBOT_GESTURE, chỉ có khi đã định vị). false = không đọc được
    static bool pose(float &x, float &y, float &yaw_deg, int timeout_ms = 3000);
    int initPoint(float x, float y, float qz, float qw, bool &accepted);

    // Log robot mới (cũ → mới). Trả số log mới, <0 nếu lỗi.
    // passive = true: không tự đăng nhập lại khi mất phiên (dùng cho việc nền, nhường web)
    int newMessages(RobotMsg *out, int max, bool passive = false);
    void markOldMessages(); // ghi nhớ log hiện có là "đã đọc"
    void clearPlanCache() { plan_cache_n_ = 0; }

    static const char *codeText(int code);

private:
    int request(int method, const char *path, const char *body, JsonDocument &out, const JsonDocument *filter,
                bool passive = false);
    // once = true: 1 lần, timeout ngắn, không thử lại, không ghi log (việc nền lúc rảnh – không giữ khoá lâu)
    int perform(int method, const char *path, const char *body, bool retry_all, bool once = false);
    bool isSeen(const char *key) const;
    void markSeen(const char *key);

    char token_[512] = "";
    int64_t login_at_ = 0;

    static constexpr int SEEN_N = 48;
    char seen_[SEEN_N][40] = {};
    int seen_pos_ = 0;

    struct PlanCache {
        char map[40], name[48], id[40];
    };
    PlanCache plan_cache_[16];
    int plan_cache_n_ = 0;
};

extern RobotApi robot;
