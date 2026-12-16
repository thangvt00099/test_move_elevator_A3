#!/usr/bin/env python3
"""
Thử nghiệm lộ trình qua thang máy, chạy 1 chiều hoặc khứ hồi.

Mỗi chuyến  [Map nguồn] → thang máy → [Map đích]:
  0. [nguồn] (tuỳ chọn) Chạy plan EL_WAIT tới cửa thang máy, chờ "cửa mở"
             (nhấn Enter, hoặc đợi DOOR_WAIT giây)
  1. [nguồn] Chạy plan EL_IN vào cabin (chế độ Walk) → chặn tự về sạc
  2. Đợi WAIT_IN_ELEVATOR giây (giả lập thang máy chạy)
  3. Đổi bản đồ sang Map đích             PUT  /robot/robotMap   {mapId}
  4. Định vị tại điểm đầu của EL_OUT (Map đích)   POST /robot/initPoint
     → chờ log 3001 Localization success
  5. [đích] Chạy plan EL_OUT ra khỏi cabin → chặn tự về sạc

Chế độ (--direction):
  ab         A → B
  ba         B → A
  roundtrip  A → B, nghỉ, rồi B → A   (mặc định)

Bản đồ tầng A gồm 2 bản (cùng dữ liệu quét):
  MAP_A        (có sạc)    – robot xuất phát ở đây; cần plan EL_IN (tuỳ chọn EL_WAIT)
  MAP_A_RETURN (không sạc) – dùng khi quay về, vì bản đồ có sạc chỉ định vị được tại trạm sạc;
                             cần plan EL_OUT
Map B (không sạc) cần EL_OUT (chiều đi) và EL_IN (chiều về).
Plan Path draw:
  EL_WAIT : vị trí bất kỳ → trước cửa thang máy          (tuỳ chọn)
  EL_IN   : trước cửa → điểm dừng trong cabin
  EL_OUT  : điểm trong cabin → ra ngoài
Vị trí định vị ở bản đồ đích lấy từ INIT_POSE (chính xác nhất), rồi Starting point, rồi điểm đầu EL_OUT.
Robot bắt đầu ở MAP_A, đã định vị, không remote control, không nằm trên trạm sạc.

Bản đồ và plan được tìm THEO TÊN (hoặc điền thẳng ID 32 ký tự).
Dùng plan Path draw làm điểm mốc nên chạy được cả trên bản đồ có trạm sạc.

Cài:   pip install requests
Chạy:  python elevator_test.py --dry-run                 (chỉ kiểm tra, robot không chạy)
       python elevator_test.py                           (khứ hồi A → B → A)
       python elevator_test.py --direction ab            (chỉ A → B)
       python elevator_test.py --direction ba            (chỉ B → A)
Ctrl+C bất cứ lúc nào → gửi /task/quit?autoReturn=false rồi thoát.
"""
import argparse
import getpass
import math
import os
import sys
import time

import requests

# ======================= CẤU HÌNH (sửa ở đây) =======================
ROBOT_HOST = "192.168.8.188"
ROBOT_ACCOUNT = "admin"
ROBOT_PASSWORD = "Zhkj123"                  # để trống → script hỏi khi chạy

# Tên (hoặc ID) bản đồ
MAP_A = "Building 12A"              # tầng A – bản đồ robot XUẤT PHÁT (cần plan EL_IN, tuỳ chọn EL_WAIT)
MAP_A_RETURN = ""    # tầng A – bản đồ dùng khi QUAY VỀ (cần plan EL_OUT). "" = dùng MAP_A
MAP_B = "Building A10_1"                       # tầng B (cần EL_OUT cho chiều đi, EL_IN cho chiều về)

# Tên plan – dùng chung cho mọi bản đồ
PLAN_WAIT = ""                       # tới cửa thang máy ("" = bỏ bước 0)
PLAN_IN = "EL_IN"                    # vào cabin
PLAN_OUT = "EL_OUT"                  # ra khỏi cabin

# Vị trí định vị trên bản đồ đích (bản đồ KHÔNG có sạc mới nhận tọa độ cụ thể).
# Robot đi THẲNG vào cabin nên đứng QUAY MẶT VÀO TRONG (~180°), khác hướng Starting point (0°).
# Giá trị dưới đây tính bằng so khớp bản đồ ngày 14/12 từ điểm cuối EL_IN hiện tại.
INIT_POSE = {
    "Building A10_1": {"x": 2.89, "y": 0.10, "yaw_deg": 177},
    "Building 12A":   {"x": 2.85, "y": 0.15, "yaw_deg": 179},    # = điểm đầu EL_OUT của Building 12A (mặt quay vào)
}
USE_START_POINT = True               # dùng Starting point nếu bản đồ không có trong INIT_POSE
START_POINT_NAME = ""

# Định vị: nếu thất bại ở vị trí chính, thử lần lượt các vị trí lệch (dx m, dy m, dyaw độ).
SETTLE_BEFORE_LOCALIZE = 3           # giây chờ robot đứng yên trước khi định vị
AFTER_LOCALIZE_WAIT = 5
LOCALIZE_CANDIDATES = [
    (0, 0, 0), (0, 0, 180),
    (0, 0, 15), (0, 0, -15),
    (0.15, 0, 0), (-0.15, 0, 0), (0, 0.15, 0), (0, -0.15, 0),
]
# Cuối cùng thử (0,0,0) – giống nút định vị trên web (định vị tại điểm tham chiếu của bản đồ)
LOCALIZE_TRY_ORIGIN = False

DOCK_AT_END = True
DOCK_MAP = "Building 12A Chargin"
DOCK_PLAN = "GO_CHARGE"
DOCK_TIMEOUT = 180

DIRECTION = "roundtrip"              # "ab", "ba" hoặc "roundtrip" (có thể đổi bằng --direction)
DOOR_WAIT = "enter"                  # chờ cửa mở ở bước 0: "enter" = nhấn Enter, hoặc số giây (vd 5)
WAIT_IN_ELEVATOR = 10                # giây đợi trong thang máy
WAIT_BETWEEN_TRIPS = 10              # khứ hồi: thời gian "làm nhiệm vụ" ở tầng B – số giây hoặc "enter"
TASK_MODE = 1                        # 1 Walk (chỉ di chuyển), 2 chỉ hút
CLEAN_INTENSITY = 1
PLAN_TIMEOUT = 300                   # giây tối đa cho mỗi plan
LOCALIZE_TIMEOUT = 45                # giây chờ định vị
POLL = 0.3
TOKEN_REFRESH_MIN = 20               # chủ động đăng nhập lại sau mỗi N phút (0 = tắt)
NET_RETRY_SECONDS = 60               # lỗi mạng (WiFi rớt ở thang máy…) → thử gửi lại trong tối đa N giây
NET_RETRY_WAIT = 2                   # giây nghỉ giữa 2 lần thử lại
RUNNING_IDLE_CONFIRM = 2             # số lần liên tiếp đọc "không chạy" mới coi là plan kết thúc
# =====================================================================

INFO = {
    3001: "Định vị thành công", 3003: "Định vị thất bại", 3005: "Đang khởi tạo định vị",
    3009: "Đang sạc – từ chối định vị", 3012: "Đang remote control – cấm định vị",
    3014: "Hủy định vị", 4027: "Nhiệm vụ vào hàng đợi", 4040: "Nhiệm vụ hoàn thành",
    5001: "Bắt đầu về sạc", 5004: "Đã hủy về sạc", 5006: "Đã về xong",
    5012: "Đã lên lộ trình về sạc", 5020: "Định vị lỗi – không về sạc được",
    6001: "EMG bấm", 6002: "EMG nhả", 9012: "Đã chuyển bản đồ",
}


def log(msg):
    print(time.strftime("%H:%M:%S"), msg, flush=True)


def is_return_msg(m):
    c, t = m.get("code"), (m.get("message") or "").lower()
    if c in (5004, 5020) or "cancel" in t or "fail" in t:
        return False
    return c in (5001, 5012) or t.startswith("return") or "start to return" in t


def yaw_to_quat(deg):
    h = math.radians(deg) / 2
    return {"x": 0, "y": 0, "z": round(math.sin(h), 6), "w": round(math.cos(h), 6)}


class StepError(Exception):
    pass


class Robot:
    def __init__(self, host, port=29876, timeout=10):
        self.base = "http://%s:%d" % (host, port)
        self.s = requests.Session()
        self.timeout = timeout
        self.seen = set()
        self._cred = None
        self._login_at = 0.0

    # ---------- đăng nhập + tự gia hạn token ----------
    def login(self, account=None, password=None):
        """Đăng nhập lần đầu (truyền account/password) hoặc đăng nhập lại (không truyền gì)."""
        if account is not None:
            self._cred = (account, password)
        account, password = self._cred
        for attempt in range(1, 4):
            try:
                r = self.s.post(self.base + "/user/login",
                                json={"account": account, "password": password}, timeout=self.timeout)
                j = r.json() if r.content else {}
            except (requests.RequestException, ValueError) as e:
                log("  Đăng nhập lỗi mạng (lần %d): %s" % (attempt, e))
                time.sleep(2)
                continue
            if j.get("code") != 200:
                raise SystemExit("Sai tài khoản / mật khẩu: %s" % (j.get("generalMessage") or j.get("message")))
            tk = r.headers.get("x-token") or r.cookies.get("ally-fleet-tool-token")
            if not tk:
                raise SystemExit("Đăng nhập OK nhưng không thấy token. Header: %s" % dict(r.headers))
            self.s.headers["x-token"] = tk
            self._login_at = time.time()
            return log("Đăng nhập OK – token mới")
        raise SystemExit("Không đăng nhập được sau 3 lần")

    @staticmethod
    def _expired(j):
        return j.get("code") == 503 or "TOKEN" in str(j.get("message", "")).upper()

    def _send(self, method, path, **kw):
        """Gửi request, tự thử lại khi lỗi mạng trong tối đa NET_RETRY_SECONDS giây.
        GET thử lại với mọi lỗi mạng. POST/PUT chỉ thử lại khi chắc chắn request CHƯA tới robot
        (không kết nối được), tránh gửi trùng lệnh như planIssued."""
        t0 = time.time()
        n = 0
        while True:
            n += 1
            try:
                return self.s.request(method, self.base + path, timeout=self.timeout, **kw)
            except requests.RequestException as e:
                not_sent = isinstance(e, requests.ConnectionError) and not isinstance(e, requests.ReadTimeout)
                retryable = method == "GET" or not_sent
                if not retryable or time.time() - t0 + NET_RETRY_WAIT > NET_RETRY_SECONDS:
                    raise
                log("  Lỗi mạng %s %s (lần %d): %s → thử lại sau %ss"
                    % (method, path, n, e.__class__.__name__, NET_RETRY_WAIT))
                time.sleep(NET_RETRY_WAIT)

    def _call(self, method, path, **kw):
        # chủ động làm mới token trước khi hết hạn
        if TOKEN_REFRESH_MIN and time.time() - self._login_at > TOKEN_REFRESH_MIN * 60:
            log("  Token đã dùng %d phút → đăng nhập lại" % TOKEN_REFRESH_MIN)
            self.login()
        for attempt in (1, 2):
            r = self._send(method, path, **kw)
            if r.headers.get("x-token"):                 # server cấp token mới kèm response
                self.s.headers["x-token"] = r.headers["x-token"]
                self._login_at = time.time()
            try:
                j = r.json()
            except ValueError:
                return {"code": r.status_code, "message": r.text[:200], "data": None}
            if self._expired(j) and attempt == 1:
                log("  Token hết hạn (%s) → đăng nhập lại và gửi lại %s %s" % (j.get("message"), method, path))
                self.login()
                continue
            return j
        return j

    def get(self, path, **q):
        return self._call("GET", path, params=q or None)

    def post(self, path, body):
        return self._call("POST", path, json=body)

    def put(self, path, body):
        return self._call("PUT", path, json=body)

    # ---------- log robot ----------
    def new_messages(self, size=20):
        j = self.get("/robot/operateMessage", period=1, page=1, pageSize=size)
        out = []
        for m in reversed(((j.get("data") or {}).get("list")) or []):
            k = m.get("messageId") or "%s|%s" % (m.get("occurTime"), m.get("code"))
            if k in self.seen:
                continue
            self.seen.add(k)
            log("    robot [%s] %s – %s" % (m.get("code"), INFO.get(m.get("code"), ""), m.get("message")))
            out.append(m)
        return out

    def mark_old_messages(self):
        self.seen.clear()
        j = self.get("/robot/operateMessage", period=1, page=1, pageSize=40)
        for m in ((j.get("data") or {}).get("list")) or []:
            self.seen.add(m.get("messageId") or "%s|%s" % (m.get("occurTime"), m.get("code")))

    # ---------- API ----------
    def current_map(self):
        return (self.get("/map/robotMap").get("data") or {}).get("mapId")

    def plan_detail(self, plan_id):
        j = self.get("/map/planDetail", planId=plan_id)
        if j.get("code") != 200 or not j.get("data"):
            raise StepError("Không đọc được plan %s: %s" % (plan_id, j.get("generalMessage") or j.get("message")))
        return j["data"]

    def start_points(self, map_id):
        j = self.get("/map/points", mapId=map_id, pointTypes="1024")
        return [p for p in (j.get("data") or []) if p.get("pointType") == 1024] if j.get("code") == 200 else []

    def running(self):
        """True/False = đang/không chạy plan; None = không đọc được (lỗi API) → chưa biết."""
        j = self.get("/map/plan/path/running")
        if j.get("code") != 200:
            return None
        return bool(j.get("data"))

    def quit_no_return(self):
        return self.get("/task/quit", autoReturn="false")

    def safe_quit(self):
        """quit(autoReturn=false) khi đang thoát vì lỗi – không được ném lỗi tiếp."""
        try:
            r = self.quit_no_return()
            log("quit(autoReturn=false) → code %s" % r.get("code"))
        except Exception as e:
            log("✘ Không gửi được quit (%s) – hủy nhiệm vụ trên web / bấm EMG!" % e)

    def pause(self):
        return self.get("/task/action", type=1)

    def go_charge(self):
        r = self.get("/task/action", type=3)
        log("task/action type=3 (về sạc) -> code %s, data=%s" % (r.get("code"), r.get("data")))
        if r.get("code") != 200:
            raise StepError("Robot không nhận lệnh về sạc: %s" % (r.get("generalMessage") or r.get("message")))
        end = time.time() + DOCK_TIMEOUT
        while time.time() < end:
            for m in self.new_messages():
                c = m.get("code")
                if c == 5006:
                    log("Robot đã về trạm sạc (5006)")
                    return True
                if c in (5004, 5020, 3003, 6001):
                    raise StepError("Về sạc thất bại: [%s] %s" % (c, m.get("message")))
            time.sleep(POLL)
        raise StepError("Hết %ss chưa thấy robot về tới trạm sạc" % DOCK_TIMEOUT)

    # ---------- bước cấp cao ----------
    def run_plan(self, plan_id, name, allow_5006=True):
        body = {"reachChargePoint": False, "planId": plan_id, "taskMode": TASK_MODE, "cleanIntensity": CLEAN_INTENSITY}
        r = self.post("/task/planIssued", body)
        log("  planIssued → code %s, data=%s" % (r.get("code"), r.get("data")))
        if r.get("code") != 200 or r.get("data") is False:
            raise StepError("Robot không nhận plan %s: %s" % (name, r.get("generalMessage") or r.get("message")))

        t0, was_running, reason = time.time(), False, None
        returning_seen = False
        idle_count, unknown_logged = 0, False
        while time.time() - t0 < PLAN_TIMEOUT:
            run = self.running()
            if run is None:
                if not unknown_logged:
                    log("  ⚠ Không đọc được trạng thái chạy plan – tiếp tục theo dõi log robot")
                    unknown_logged = True
            else:
                unknown_logged = False
                idle_count = 0 if run else idle_count + 1
            if run and not was_running:
                log("  Robot đang chạy %s…" % name)
            was_running = was_running or bool(run)
            for m in self.new_messages():
                if is_return_msg(m):
                    returning_seen = True
                    reason = "robot muốn về sạc (%s)" % m.get("code")
                elif m.get("code") == 4040 and not returning_seen:                       # Task finished – chặn ngay trước khi về sạc
                    reason = "nhiệm vụ hoàn thành (4040)"
                elif m.get("code") in (6001, 3003, 5020):
                    raise StepError("Sự cố khi chạy %s: [%s] %s" % (name, m.get("code"), m.get("message")))
            if reason:
                break
            # chỉ coi là kết thúc khi ĐỌC ĐƯỢC "không chạy" vài lần liên tiếp (run=None không tính)
            if was_running and idle_count >= RUNNING_IDLE_CONFIRM:
                reason = "plan kết thúc"
                break
            time.sleep(POLL)
        else:
            self.quit_no_return()
            raise StepError("%s chạy quá %ss" % (name, PLAN_TIMEOUT))

        log("  %s: %s → chặn về sạc" % (name, reason))
        self.cancel_return(already_returning=returning_seen, allow_5006=allow_5006)
        log("  ✔ %s xong" % name)

    def cancel_return(self, already_returning=False, watch=6, timeout=20, allow_5006=True):
        """Hủy chuyến về sạc tự động.
        Robot báo 4040 (xong) TRƯỚC, rồi ~1s sau mới 5012 (lên lộ trình về sạc). quit gửi trước 5012
        không có tác dụng → gửi quit mỗi khi thấy 5012/5001, chỉ coi là xong khi nhận 5004."""
        last_quit = 0.0
        if already_returning:
            self.quit_no_return()
            last_quit = time.time()
        returning = already_returning
        t0 = time.time()
        while time.time() - t0 < timeout:
            for m in self.new_messages():
                if m.get("code") == 5004:
                    log("  ✔ Đã hủy về sạc (5004) – robot dừng tại chỗ")
                    return True
                if m.get("code") == 5006 and not allow_5006:
                    # Sau EL_OUT: Starting point nằm TRONG cabin → 5006 nghĩa là robot đã tự chạy ngược vào thang máy
                    raise StepError("Robot đã tự 'về' Starting point (trong cabin) trước khi kịp hủy – "
                                    "robot KHÔNG còn ở cuối plan ra. Kiểm tra vị trí robot.")
                if m.get("code") == 5006:
                    # Bản đồ không trạm sạc: "về sạc" = về Starting point. Nếu Starting point
                    # ở ngay chỗ robot đang đứng (vd trong cabin) thì robot "về" xong ngay.
                    log("  ⚠ Robot báo đã về xong (5006) – trên bản đồ không sạc robot về Starting point. "
                        "Kiểm tra robot vẫn ở đúng chỗ.")
                    return True
                if is_return_msg(m):
                    returning = True
                    if time.time() - last_quit > 1.0:
                        log("  Robot lên lộ trình về sạc → gửi quit(autoReturn=false)")
                        self.quit_no_return()
                        last_quit = time.time()
            if returning and time.time() - last_quit > 3:      # gửi lại nếu chưa có 5004
                log("  Chưa thấy 5004 → gửi lại quit(autoReturn=false)")
                self.quit_no_return()
                last_quit = time.time()
            if not returning and time.time() - t0 > watch:      # không có chuyến về sạc nào
                return True
            time.sleep(POLL)
        raise StepError("Không hủy được chuyến về sạc sau %ss – bấm EMG / hủy trên web" % timeout)

    def switch_map(self, map_id):
        r = self.put("/robot/robotMap", {"mapId": map_id})
        log("  robotMap → code %s, data=%s" % (r.get("code"), r.get("data")))
        if r.get("code") != 200 and "return" in str(r.get("generalMessage") or r.get("message")).lower():
            log("  Robot đang trên đường về sạc → hủy rồi đổi map lại")
            self.cancel_return(already_returning=True)
            time.sleep(1)
            r = self.put("/robot/robotMap", {"mapId": map_id})
            log("  robotMap (lần 2) → code %s, data=%s" % (r.get("code"), r.get("data")))
        if r.get("code") != 200:
            raise StepError("Không đổi được bản đồ: %s" % (r.get("generalMessage") or r.get("message")))
        end, switched, auto_started, result = time.time() + 15, False, False, None
        while time.time() < end and not switched:
            # Giữ lại cả 3001/3003 – robot có thể định vị xong ngay trong lúc chờ đổi map
            for m in self.new_messages():
                c = m.get("code")
                if c == 3005:
                    auto_started, result = True, None      # lượt định vị mới → bỏ kết quả trước đó
                elif c == 3001:
                    result = True
                elif c == 3003:
                    result = False
            switched = self.current_map() == map_id
            if not switched:
                time.sleep(0.5)
        if not switched:
            raise StepError("Hết 15s mà robot chưa chuyển sang bản đồ %s" % map_id)
        log("  ✔ Robot đã dùng bản đồ mới")
        if result is True:
            log("  ✔ Robot tự định vị thành công sau khi đổi map → bỏ qua initPoint")
            return True
        if result is False:
            log("  Lượt tự định vị thất bại → script sẽ đặt vị trí")
            return False

        # Robot TỰ chạy 1 lượt định vị (~30s) ngay khi đổi map → phải chờ xong,
        # nếu không initPoint của script gửi chen vào sẽ bị bỏ qua.
        log("  Chờ lượt tự định vị sau khi đổi map kết thúc (tối đa %ss)…" % LOCALIZE_TIMEOUT)
        end = time.time() + (LOCALIZE_TIMEOUT if auto_started else 6)
        while time.time() < end:
            for m in self.new_messages():
                c = m.get("code")
                if c == 3005 and not auto_started:
                    auto_started = True
                    end = time.time() + LOCALIZE_TIMEOUT
                elif c == 3001:
                    log("  ✔ Robot tự định vị thành công sau khi đổi map → bỏ qua initPoint")
                    return True
                elif c == 3003:
                    log("  Lượt tự định vị thất bại → script sẽ đặt vị trí")
                    return False
            time.sleep(POLL)
        if auto_started:
            log("  Lượt tự định vị chưa báo kết quả – vẫn tiếp tục")
        return False

    @staticmethod
    def _localize_result(msgs):
        """Kết quả định vị trong 1 loạt log (cũ → mới): True 3001, False 3003, None chưa có."""
        res = None
        for m in msgs:
            c = m.get("code")
            if c in (3009, 3012):
                raise StepError("Robot từ chối định vị: %s" % m.get("message"))
            if c == 3005:
                res = None                     # một lượt định vị mới bắt đầu
            elif c == 3001:
                res = True
            elif c == 3003:
                res = False
        return res

    LATE = "late"   # _try_localize: 3001 tới muộn của lượt định vị TRƯỚC – robot đã định vị, không gửi initPoint

    def _try_localize(self, x, y, yaw_deg, quat, label):
        # Đọc hết log còn tồn trước khi gửi, để kết quả muộn của lượt trước không bị tính cho lượt này.
        stale = self._localize_result(self.new_messages())
        if stale is True:
            log("  ⚠ 3001 của lượt định vị trước tới muộn → robot ĐÃ định vị, không gửi initPoint %s" % label)
            return self.LATE
        if stale is False:
            log("  (bỏ qua 3003 tới muộn của lượt định vị trước)")
        body = {"position": {"x": round(x, 4), "y": round(y, 4), "z": 0}, "orientation": quat or yaw_to_quat(yaw_deg)}
        r = self.post("/robot/initPoint", body)
        log("  initPoint %s (x=%.2f, y=%.2f, hướng=%.0f°) → code %s, data=%s"
            % (label, x, y, yaw_deg, r.get("code"), r.get("data")))
        if r.get("code") != 200 or r.get("data") is False:
            self._localize_result(self.new_messages())     # chỉ để bắt 3009/3012
            return False
        end = time.time() + LOCALIZE_TIMEOUT
        while time.time() < end:
            res = self._localize_result(self.new_messages())
            if res is not None:
                return res
            time.sleep(POLL)
        log("  hết %ss chưa có kết quả định vị" % LOCALIZE_TIMEOUT)
        return False

    def localize(self, x, y, yaw_deg, quat=None):
        if SETTLE_BEFORE_LOCALIZE:
            log("  Chờ robot đứng yên %ss" % SETTLE_BEFORE_LOCALIZE)
            time.sleep(SETTLE_BEFORE_LOCALIZE)
        # lượt trước đó: ban đầu là lượt robot tự định vị sau khi đổi map
        prev = ("lượt tự định vị sau khi đổi map", None)

        def success(label, offset):
            log("  ✔ Định vị thành công ở %s" % label)
            if offset:
                log("  ⚠ Vị trí đúng lệch so với điểm cấu hình: dx=%+.2f dy=%+.2f hướng%+d°. "
                    "Nên chỉnh lại điểm/plan cho khớp." % offset)

        for i, (dx, dy, dyaw) in enumerate(LOCALIZE_CANDIDATES, 1):
            exact = (dx, dy, dyaw) == (0, 0, 0)
            yaw = (yaw_deg + dyaw + 180) % 360 - 180
            label = "lần %d/%d%s" % (i, len(LOCALIZE_CANDIDATES),
                                     "" if exact else " [lệch dx=%+.2f dy=%+.2f hướng%+d°]" % (dx, dy, dyaw))
            res = self._try_localize(x + dx, y + dy, yaw, quat if exact else None, label)
            if res == self.LATE:
                return success(prev[0] + " (kết quả tới muộn)", prev[1])
            if res:
                return success(label, None if exact else (dx, dy, dyaw))
            prev = (label, None if exact else (dx, dy, dyaw))
            time.sleep(2)
        if LOCALIZE_TRY_ORIGIN:
            label = "gốc bản đồ (0,0,0) – giống nút định vị trên web"
            res = self._try_localize(0, 0, 0, {"x": 0, "y": 0, "z": 0, "w": 1}, label)
            if res == self.LATE:
                return success(prev[0] + " (kết quả tới muộn)", prev[1])
            if res:
                log("  ✔ Định vị thành công ở %s" % label)
                log("  ⚠ Robot đang ở gốc bản đồ – điểm cấu hình trong script không khớp thực tế.")
                return
            prev = (label, None)
        # 3001 của lần thử cuối có thể tới sau khi hết giờ
        time.sleep(2)
        if self._localize_result(self.new_messages()) is True:
            return success(prev[0] + " (kết quả tới muộn)", prev[1])
        raise StepError("Định vị thất bại sau %d vị trí thử" % (len(LOCALIZE_CANDIDATES) + bool(LOCALIZE_TRY_ORIGIN)))

def pose_from_point(p, source):
    o = p.get("orientation") or {"x": 0, "y": 0, "z": 0, "w": 1}
    yaw = math.degrees(2 * math.atan2(o.get("z", 0), o.get("w", 1)))
    quat = {"x": o.get("x", 0), "y": o.get("y", 0), "z": o.get("z", 0), "w": o.get("w", 1)}
    return {"x": p["position"]["x"], "y": p["position"]["y"], "yaw_deg": yaw, "quat": quat, "source": source}


def is_id(s):
    return len(s) == 32 and all(c in "0123456789abcdef" for c in s.lower())


def resolve_map(rb, name_or_id):
    maps = rb.get("/map/maps").get("data") or []
    for m in maps:
        if m.get("mapId") == name_or_id or m.get("mapName") == name_or_id:
            return m["mapId"], m.get("mapName")
    sys.exit("Không thấy bản đồ '%s'. Có: %s" % (name_or_id, ", ".join(m.get("mapName", "?") for m in maps)))


def resolve_plan(rb, map_id, map_name, name_or_id):
    if is_id(name_or_id):
        d = rb.plan_detail(name_or_id)
        if d.get("mapId") != map_id:
            sys.exit("Plan %s không thuộc bản đồ '%s'" % (name_or_id, map_name))
        return d
    plans = rb.get("/map/plans", mapId=map_id).get("data") or []
    hit = [p for p in plans if p.get("planName") == name_or_id]
    if not hit:
        sys.exit("Bản đồ '%s' không có plan tên '%s'. Có: %s"
                 % (map_name, name_or_id, ", ".join(p.get("planName", "?") for p in plans) or "(trống)"))
    if len(hit) > 1:
        log("Cảnh báo: '%s' có %d plan cùng tên '%s' → dùng plan đầu tiên" % (map_name, len(hit), name_or_id))
    d = rb.plan_detail(hit[0]["planId"])
    if d.get("planType") != 0:
        log("Cảnh báo: plan '%s' có planType=%s (Path draw là 0)" % (name_or_id, d.get("planType")))
    return d


def wait_input(setting, prompt):
    if str(setting).lower() == "enter":
        input(time.strftime("%H:%M:%S") + " >>> " + prompt + " Nhấn Enter để tiếp tục… ")
    else:
        log("  Đợi %ss" % setting)
        time.sleep(float(setting))


def choose_pose(rb, d_out, map_id, map_name):
    manual = INIT_POSE.get(map_name) or INIT_POSE.get(map_id)
    if manual:
        return dict(manual, quat=None, source="INIT_POSE['%s'] (điền tay)" % map_name)
    if USE_START_POINT:
        pts = rb.start_points(map_id)
        if START_POINT_NAME:
            pts = [p for p in pts if p.get("pointName") == START_POINT_NAME]
        if pts:
            return pose_from_point(pts[0], "Starting point '%s'" % pts[0].get("pointName"))
        log("  '%s' không có Starting point phù hợp → dùng điểm đầu của %s" % (map_name, PLAN_OUT))
    p = (d_out.get("points") or [None])[0]
    if not p:
        sys.exit("Plan %s trên '%s' không có điểm nào để định vị" % (PLAN_OUT, map_name))
    return pose_from_point(p, "điểm đầu của %s" % PLAN_OUT)


def desc(d):
    pts = d.get("points") or []
    if not pts:
        return "'%s' (0 điểm)" % d.get("planName")
    f, l = pts[0]["position"], pts[-1]["position"]
    return "'%s' (%d điểm: (%.2f, %.2f) → (%.2f, %.2f))" % (d.get("planName"), len(pts), f["x"], f["y"], l["x"], l["y"])


def load_map(rb, name_or_id, need):
    """Tìm bản đồ + các plan cần dùng trên bản đồ đó. need ⊂ {"wait", "in", "out"}."""
    mid, mname = resolve_map(rb, name_or_id)
    m = {"id": mid, "name": mname, "wait": None, "in": None, "out": None}
    if "wait" in need and PLAN_WAIT:
        m["wait"] = resolve_plan(rb, mid, mname, PLAN_WAIT)
    if "in" in need:
        m["in"] = resolve_plan(rb, mid, mname, PLAN_IN)
    if "out" in need:
        m["out"] = resolve_plan(rb, mid, mname, PLAN_OUT)
    return m


def plan_trip(rb, src, dst):
    """Kiểm tra trước 1 chuyến src → dst, in tóm tắt, trả về vị trí định vị ở dst."""
    pose = choose_pose(rb, dst["out"], dst["id"], dst["name"])
    log("Chuyến '%s' → '%s':" % (src["name"], dst["name"]))
    if src["wait"]:
        log("  0. tới cửa  [%s] %s" % (src["name"], desc(src["wait"])))
    log("  1. vào cabin [%s] %s" % (src["name"], desc(src["in"])))
    log("  4. định vị   [%s] (%.2f, %.2f, hướng %.0f°) – %s"
        % (dst["name"], pose["x"], pose["y"], pose["yaw_deg"], pose["source"]))
    log("  5. ra cabin  [%s] %s" % (dst["name"], desc(dst["out"])))
    return pose


def run_trip(rb, src, dst, pose, tag):
    """Chạy 1 chuyến. Ném StepError kèm tên bước nếu lỗi."""
    def step(name):
        rb.current_step = "%s %s" % (tag, name)
        log("=== %s ===" % rb.current_step)

    if src["wait"]:
        step("0. Tới cửa thang máy ('%s')" % src["name"])
        rb.run_plan(src["wait"]["planId"], "plan tới cửa thang máy")
        wait_input(DOOR_WAIT, "Robot đang chờ trước cửa thang máy ('%s')." % src["name"])

    step("1. Vào thang máy ('%s')" % src["name"])
    rb.run_plan(src["in"]["planId"], "plan vào thang máy")

    step("2. Đợi trong thang máy %ss" % WAIT_IN_ELEVATOR)
    time.sleep(WAIT_IN_ELEVATOR)

    step("3. Đổi sang bản đồ '%s'" % dst["name"])
    already = rb.switch_map(dst["id"])

    step("4. Định vị lại trên '%s'" % dst["name"])
    if already:
        log("  Đã định vị ngay khi đổi map – bỏ qua bước này")
    else:
        rb.localize(pose["x"], pose["y"], pose["yaw_deg"], pose.get("quat"))
    if AFTER_LOCALIZE_WAIT:
        log("Chờ %ss cho định vị ổn định" % AFTER_LOCALIZE_WAIT)
        time.sleep(AFTER_LOCALIZE_WAIT)

    step("5. Ra khỏi thang máy ('%s')" % dst["name"])
    rb.run_plan(dst["out"]["planId"], "plan ra khỏi thang máy", allow_5006=False)
    log("=== %s xong: robot đã tới '%s' ===" % (tag, dst["name"]))

def plan_dock(rb, a_map):
    """Kiểm tra trước bước về sạc: plan DOCK_PLAN trên a_map + bản đồ DOCK_MAP."""
    plan = resolve_plan(rb, a_map["id"], a_map["name"], DOCK_PLAN)
    dmid, dmname = resolve_map(rb, DOCK_MAP)
    log("Về sạc:")
    log("  6. tới trạm sạc [%s] %s" % (a_map["name"], desc(plan)))
    log("  7. đổi map      [%s] → định vị tại trạm sạc → về sạc (type=3)" % dmname)
    return {"a_name": a_map["name"], "plan": plan, "map_id": dmid, "map_name": dmname}

def run_dock(rb, d):
    def step(name):
        rb.current_step = "[Về sạc] %s" % name
        log("=== %s ===" % rb.current_step)

    step("6. Tới trước trạm sạc ('%s')" % d["a_name"])
    rb.run_plan(d["plan"]["planId"], "plan tới trạm sạc", allow_5006=False)

    step("7. Đổi sang bản đồ có sạc '%s'" % d["map_name"])
    if not rb.switch_map(d["map_id"]):
        step("8. Định vị tại trạm sạc")
        if not rb._try_localize(0, 0, 0, {"x": 0, "y": 0, "z": 0, "w": 1}, "tại trạm sạc (giống nút trên web)"):
            raise StepError("Không định vị được trên '%s' – robot chưa đứng đúng trước trạm sạc. "
                            "Chỉnh điểm cuối plan %s sát / đúng hướng điểm sạc hơn." % (d["map_name"], DOCK_PLAN))
        log("  ✔ Định vị thành công tại trạm sạc")

    step("9. Về sạc")
    rb.go_charge()

def main():
    ap = argparse.ArgumentParser(description="Thử lộ trình qua thang máy giữa Map A và Map B")
    ap.add_argument("--dry-run", action="store_true", help="chỉ kiểm tra cấu hình, không chạy robot")
    ap.add_argument("--direction", choices=["ab", "ba", "roundtrip", "dock"], default=DIRECTION,
                    help="ab: MAP_A→MAP_B · ba: MAP_B→MAP_A_RETURN · roundtrip: cả hai · "
                         "dock: chỉ chạy bước về sạc (mặc định %s)" % DIRECTION)
    ap.add_argument("--no-dock", action="store_true", help="không về sạc khi xong lộ trình")
    a = ap.parse_args()

    missing = [n for n in ("MAP_A", "MAP_B", "PLAN_IN", "PLAN_OUT") if not globals()[n]]
    if missing:
        sys.exit("Chưa điền cấu hình: %s (sửa ở đầu file)" % ", ".join(missing))

    rb = Robot(ROBOT_HOST)
    rb.current_step = "?"
    rb.login(ROBOT_ACCOUNT, ROBOT_PASSWORD or os.environ.get("ROBOT_PASSWORD") or getpass.getpass("Mật khẩu: "))

    # ---- tìm bản đồ / plan + kiểm tra từng chuyến ----
    a_ret = MAP_A_RETURN or MAP_A
    if a.direction == "ab":
        names = [(MAP_A, MAP_B)]
    elif a.direction == "ba":
        names = [(MAP_B, a_ret)]
    elif a.direction == "dock":
        names = []
    else:
        names = [(MAP_A, MAP_B), (MAP_B, a_ret)]
    need = {}
    for s_name, d_name in names:
        need.setdefault(s_name, set()).update({"wait", "in"})
        need.setdefault(d_name, set()).add("out")

    do_dock = a.direction == "dock" or (DOCK_AT_END and not a.no_dock and a.direction in ("ba", "roundtrip"))
    if do_dock:
        if not (DOCK_MAP and DOCK_PLAN):
            sys.exit("Chưa điền DOCK_MAP / DOCK_PLAN (hoặc chạy với --no-dock)")
        need.setdefault(a_ret, set())
    loaded = {n: load_map(rb, n, need[n]) for n in need}
    legs = [(loaded[s_name], loaded[d_name]) for s_name, d_name in names]
    if legs:
        log("Chế độ: %s%s" % (" → ".join([legs[0][0]["name"]] + [d["name"] for _, d in legs]),
                              " → về sạc" if do_dock else ""))
    trips = [(src, dst, plan_trip(rb, src, dst)) for src, dst in legs]
    dock = plan_dock(rb, loaded[a_ret]) if do_dock else None

    start = legs[0][0] if legs else loaded[a_ret]
    if rb.current_map() != start["id"]:
        sys.exit("Robot đang không ở bản đồ xuất phát '%s'. Chuyển sang '%s' và định vị trước." % (start["name"], start["name"]))
    if a.dry_run:
        return log("Dry-run OK – cấu hình hợp lệ, robot không di chuyển.")

    rb.mark_old_messages()
    try:
        for i, (src, dst, pose) in enumerate(trips):
            if i > 0:
                rb.current_step = "nghỉ giữa 2 chiều"
                log("=== Nghỉ trước chiều về ===")
                wait_input(WAIT_BETWEEN_TRIPS, "Robot đã ở '%s', sẵn sàng chạy chiều về '%s'." % (src["name"], dst["name"]))
            tag = "[Chiều %d/%d %s→%s]" % (i + 1, len(trips), src["name"], dst["name"])
            run_trip(rb, src, dst, pose, tag)
        if dock:
            if trips:
                rb.current_step = "nghỉ trước khi về sạc"
                log("=== Nghỉ trước khi về sạc ===")
                wait_input(WAIT_BETWEEN_TRIPS, "Robot đã ra khỏi thang ở '%s', sẵn sàng về sạc." % dock["a_name"])
            run_dock(rb, dock)
        log("=== HOÀN THÀNH toàn bộ lộ trình ===")
    except StepError as e:
        log("✘ Dừng ở bước %s: %s" % (rb.current_step, e))
        rb.safe_quit()
        sys.exit(1)
    except KeyboardInterrupt:
        log("Ctrl+C ở bước %s → quit(autoReturn=false)" % rb.current_step)
        rb.safe_quit()
        sys.exit(130)
    except (Exception, SystemExit) as e:
        # mất mạng quá lâu, đăng nhập lại thất bại, EOFError ở input()… → vẫn phải dừng robot
        log("✘ Lỗi ở bước %s: %s: %s → quit(autoReturn=false)" % (rb.current_step, e.__class__.__name__, e))
        rb.safe_quit()
        sys.exit(1)


if __name__ == "__main__":
    try:
        main()
    except requests.RequestException as e:
        sys.exit("Không kết nối được robot: %s" % e)