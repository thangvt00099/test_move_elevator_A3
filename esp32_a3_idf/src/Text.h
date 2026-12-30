#pragma once
#include <cctype>
#include <cstddef>

// Chép src sang dst (tối đa n-1 byte), đổi chữ ASCII thành chữ thường – để tìm chuỗi không phân biệt hoa/thường
inline void lowerCopy(char *dst, size_t n, const char *src)
{
    size_t i = 0;
    for (; src[i] && i + 1 < n; i++)
        dst[i] = char(std::tolower(static_cast<unsigned char>(src[i])));
    dst[i] = 0;
}
