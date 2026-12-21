#pragma once
// Lệnh gõ qua Serial Monitor (115200 baud), mỗi lệnh 1 dòng.
// Lệnh từ web (Console::exec) chạy chung hàng đợi với Serial, lần lượt từng lệnh.
namespace Console {
void begin();
bool exec(const char *line); // false nếu hàng đợi đầy
}
