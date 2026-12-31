// Thao tác thang của task Trip: gửi lệnh, gọi thang (gọi lại nếu chưa được), thử từng bước
#include "TripInternal.h"

#include <cstdio>
#include <cstring>

#include "config.h"
#include "Lift.h"
#include "Log.h"

namespace TripImpl
{
    // Lỗi làm lệnh gọi hỏng → gọi lại. Lỗi khác (camera mất tín hiệu, cảnh báo, thông tin…) chỉ ghi log.
    bool isCallError(const char *code) {
        static const char *const CALL_ERRS[] = {"SE3-01", "SE3-02", "SE3-03", "AE1-01", "AE1-02", "AE1-03",
                                                "AE3-03", "AE3-04", "AE3-05", "AW3-02", "BE1-01", "BE2-01",
                                                "BE2-02", "BE3-03"};
        for (const char *c : CALL_ERRS) {
            if (std::strcmp(code, c) == 0) {
                return true;
            }
        }
        return false;
    }
    // ---------------- Thang máy ----------------
    bool liftCommand(int8_t param)
    {
        char pb[24];
        LiftResult r = Lift::command(param);
        if (r == LiftResult::OK)
            return true;
        return fail("thang không nhận lệnh %s: %s", Lift::paramText(param, pb, sizeof(pb)), Lift::resultText(r));
    }

    // Gọi thang tới tầng `floor` rồi chờ thang đứng ở tầng đó, cửa mở.
    // Gọi không được thì GỌI LẠI, tối đa LIFT_ARRIVE_TIMEOUT_S:
    //  - thang không nhận lệnh (không phản hồi / từ chối) → gọi lại sau LIFT_CALL_RETRY_S;
    //  - thang báo lỗi (quá tải, camera thấy đầy, cửa không mở…) → gọi lại sau LIFT_CALL_RETRY_S;
    //  - đã nhận lệnh mà quá LIFT_RECALL_S chưa thấy mở cửa ở tầng đó → gọi lại.
    bool callLift(int floor, bool close_after_call)
    {
        char pb[24];
        const char *what = Lift::paramText(int8_t(floor), pb, sizeof(pb));
        int64_t t0 = nowMs(), err_since = t0 - 1, next_call = t0, lost_logged = 0;
        int calls = 0;
        char last[96] = "thang chưa nhận lệnh gọi";
        while (nowMs() - t0 < LIFT_ARRIVE_TIMEOUT_S * 1000LL)
        {
            if (stopped())
                return false;
            LiftStatus s = Lift::status();
            if (s.valid && s.floor == floor && s.motion == MOTION_STOPPED && s.door == DOOR_OPENED)
            {
                logf("  ✔ Thang ở tầng %d, cửa mở%s", floor, calls > 1 ? " (sau khi gọi lại)" : "");
                return true;
            }
            LiftError e[4];
            int n = Lift::errorsSince(err_since, e, 4);
            for (int i = 0; i < n; i++)
            {
                if (e[i].at_ms > err_since) {
                    err_since = e[i].at_ms;
                }
                if (!isCallError(e[i].code)) {
                    continue;
                }
                std::snprintf(last, sizeof(last), "thang báo %s: %s", e[i].code, Lift::errorText(e[i].code));
                logf("  ⚠ %s → gọi lại sau %d s", last, LIFT_CALL_RETRY_S);
                next_call = nowMs() + LIFT_CALL_RETRY_S * 1000LL;
            }
            if (!Lift::alive() && nowMs() - lost_logged > 15000)
            {
                lost_logged = nowMs();
                std::snprintf(last, sizeof(last), "mất tín hiệu thang quá %d s", LIFT_LOST_S);
                logf("  ⚠ %s – vẫn tiếp tục gọi", last);
            }
            if (nowMs() >= next_call)
            {
                calls++;
                if (calls > 1)
                    logf("  Gọi lại thang %s (lần %d, đã chờ %lld s)", what, calls, (long long)((nowMs() - t0) / 1000));
                LiftResult r = Lift::command(int8_t(floor));
                if (stopped())
                    return false;
                if (r == LiftResult::OK)
                {
                    if (calls == 1)
                        logf("  ✔ Thang nhận lệnh gọi, chờ tới tầng %d mở cửa (gọi lại mỗi %d s nếu chưa tới, tối đa %d s)",
                             floor, LIFT_RECALL_S, LIFT_ARRIVE_TIMEOUT_S);

                    if (close_after_call) {
                        close_after_call = false; //chỉ đóng 1 lần
                        Lift::holdDoor(false); // thang nhận lệnh gọi -> thôi giữ cửa
                        if (Lift::command(LIFT_CMD_CLOSE) == LiftResult::OK)
                            logf("  ✔ Đã gửi đóng cửa ngay sau lệnh gọi");
                        else
                            logf("  ⚠ Thang không nhận lệnh đóng cửa – thang sẽ tự đóng");
                    }
                    next_call = nowMs() + LIFT_RECALL_S * 1000LL;
                    std::snprintf(last, sizeof(last), "chưa thấy thang ở tầng %d mở cửa", floor);
                }
                else
                {
                    std::snprintf(last, sizeof(last), "thang không nhận lệnh %s: %s", what, Lift::resultText(r));
                    logf("  ⚠ %s → gọi lại sau %d s", last, LIFT_CALL_RETRY_S);
                    next_call = nowMs() + LIFT_CALL_RETRY_S * 1000LL;
                }
            }
            sleepMs(200);
        }
        return fail("hết %d s, đã gọi %d lần mà thang chưa tới tầng %d mở cửa (%s)", LIFT_ARRIVE_TIMEOUT_S, calls, floor,
                    last);
    }

    // ---------------- Thử thang từng bước (không đụng robot) ----------------
    bool jobLiftCall(int floor, bool close_after_call)
    {
        setStep("Gọi thang tới tầng %d", floor);
        if (!Lift::radioOk())
            return fail("LoRa chưa sẵn sàng");
        if (!close_after_call) {
            LiftResult pr = Lift::command(LIFT_CMD_PING);
            if (pr == LiftResult::OK)
                logf("  ✔ Thang trả lời ping");
            else
                logf("  ⚠ Thang không trả lời ping (%s) – vẫn gọi, gọi lại nếu chưa được", Lift::resultText(pr));
        }
        if (!callLift(floor, close_after_call))
            return false;
        Lift::holdDoor(true);
        logf("✔ Thang ĐANG GIỮ CỬA ở tầng %d (gửi mở cửa mỗi %d s). Gõ 'nhathang' để nhả.", floor, DOOR_HOLD_PERIOD_S);
        return true;
    }

    bool jobLiftFree()
    {
        setStep("Nhả thang");
        Lift::holdDoor(false);
        logf("  ✔ Thôi giữ cửa");
        if (!liftCommand(LIFT_CMD_CLOSE))
            return false;
        logf("✔ Thang nhận lệnh đóng cửa – đã nhả thang");
        return true;
    }
} // namespace TripImpl
