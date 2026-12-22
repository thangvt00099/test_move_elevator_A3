#pragma once
// Lệnh gõ qua Serial Monitor (115200 baud), mỗi lệnh 1 dòng.
// Lệnh từ web (Console::exec) chạy chung hàng đợi với Serial, lần lượt từng lệnh.
namespace Console {
void begin();
bool exec(const char *line); // false nếu hàng đợi đầy
// Lệnh đang chạy (rỗng nếu không) và số lệnh đang chờ – cho web hiển thị
void busy(char *robot_cmd, int n1, char *lift_cmd, int n2, int &queued);
}
