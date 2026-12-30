#include "RobotApi.h"

#include <cerrno>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "Log.h"
#include "Mode.h"
#include "lwip/sockets.h"

// ---------------- Vị trí robot qua WebSocket (client tối giản) ----------------
namespace
{
    // Đọc đủ n byte (dst = nullptr: đọc bỏ). false khi lỗi / đóng / hết hạn.
    bool wsRead(int s, char *dst, size_t n, int64_t deadline)
    {
        char skip[128];
        while (n > 0)
        {
            if (nowMs() > deadline)
                return false;
            size_t want = dst ? n : (n < sizeof(skip) ? n : sizeof(skip));
            int r = recv(s, dst ? dst : skip, want, 0);
            if (r == 0)
                return false;
            if (r < 0)
            {
                if (errno == EAGAIN || errno == EWOULDBLOCK)
                    continue;
                return false;
            }
            n -= size_t(r);
            if (dst)
                dst += r;
        }
        return true;
    }
}

bool RobotApi::pose(float &x, float &y, float &yaw_deg, int timeout_ms)
{
    if (Mode::liftOnly())
        return false;
    const int64_t deadline = nowMs() + timeout_ms;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0)
        return false;
    struct Closer
    {
        int s;
        ~Closer() { close(s); }
    } closer{s};

    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(ROBOT_WS_PORT);
    if (inet_pton(AF_INET, ROBOT_HOST, &a.sin_addr) != 1)
        return false;
    // connect không chặn, chờ tối đa tới deadline
    int fl = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, fl | O_NONBLOCK);
    if (connect(s, reinterpret_cast<sockaddr *>(&a), sizeof(a)) < 0 && errno != EINPROGRESS)
        return false;
    fd_set wf;
    FD_ZERO(&wf);
    FD_SET(s, &wf);
    int64_t left = deadline - nowMs();
    timeval tv{time_t(left / 1000), suseconds_t((left % 1000) * 1000)};
    if (left <= 0 || select(s + 1, nullptr, &wf, nullptr, &tv) != 1)
        return false;
    int soerr = 0;
    socklen_t sl = sizeof(soerr);
    getsockopt(s, SOL_SOCKET, SO_ERROR, &soerr, &sl);
    if (soerr)
        return false;
    fcntl(s, F_SETFL, fl & ~O_NONBLOCK);
    timeval rt{0, 300 * 1000};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &rt, sizeof(rt));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &rt, sizeof(rt));

    char req[220];
    int n = std::snprintf(req, sizeof(req),
                          "GET /robot HTTP/1.1\r\nHost: %s:%d\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                          "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n",
                          ROBOT_HOST, ROBOT_WS_PORT);
    if (send(s, req, n, 0) != n)
        return false;

    // Đọc phần đầu HTTP từng byte tới \r\n\r\n (không lấn sang khung WebSocket)
    char hdr[256];
    size_t hl = 0;
    while (true)
    {
        if (!wsRead(s, hdr + hl, 1, deadline))
            return false;
        hl++;
        if (hl >= 4 && std::memcmp(hdr + hl - 4, "\r\n\r\n", 4) == 0)
            break;
        if (hl >= sizeof(hdr) - 1)
            hl = sizeof(hdr) / 2, std::memmove(hdr, hdr + sizeof(hdr) / 2, hl); // giữ nửa sau
    }
    hdr[hl] = 0;
    if (!std::strstr(hdr, " 101"))
        return false;

    char msg[512];
    while (true)
    {
        unsigned char h[2];
        if (!wsRead(s, reinterpret_cast<char *>(h), 2, deadline))
            return false;
        int op = h[0] & 0x0F;
        bool masked = h[1] & 0x80;
        uint64_t len = h[1] & 0x7F;
        if (len == 126 || len == 127)
        {
            unsigned char e[8];
            int k = len == 126 ? 2 : 8;
            if (!wsRead(s, reinterpret_cast<char *>(e), k, deadline))
                return false;
            len = 0;
            for (int i = 0; i < k; i++)
                len = (len << 8) | e[i];
        }
        unsigned char mask[4] = {};
        if (masked && !wsRead(s, reinterpret_cast<char *>(mask), 4, deadline))
            return false;
        if (op == 8)
            return false; // robot đóng kết nối
        if (op != 1 || len >= sizeof(msg))
        {
            if (len > 1024 * 1024 || !wsRead(s, nullptr, size_t(len), deadline))
                return false;
            continue;
        }
        if (!wsRead(s, msg, size_t(len), deadline))
            return false;
        if (masked)
            for (uint64_t i = 0; i < len; i++)
                msg[i] ^= char(mask[i % 4]);
        msg[len] = 0;
        if (!std::strstr(msg, "\"ROBOT_GESTURE\""))
            continue;
        JsonDocument d;
        if (deserializeJson(d, msg, size_t(len)))
            continue;
        JsonObject c = d["content"];
        if (c["position"]["x"].isNull())
            continue;
        x = c["position"]["x"] | 0.0f;
        y = c["position"]["y"] | 0.0f;
        yaw_deg = yawDeg(c["orientation"]);
        return true;
    }
}
