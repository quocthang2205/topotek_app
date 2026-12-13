---
phase: 2
title: Protocol core
status: completed
priority: P1
effort: ''
dependencies:
  - 1
---

# Phase 2: Protocol core

## Overview

Dựng và đọc gói Topotek, mã hóa dữ liệu. Code thuần, không IO.

## Requirements

- Đủ 4 loại header, CRC, gói `TMP` không có ký tự rw, data nhị phân (`GPS`, `UAV`).
- Gói sai CRC hoặc thiếu byte bị loại (bản Python đọc `crc_ok` nhưng không dùng để loại).
- Dữ liệu từ mạng là không tin cậy: kiểm độ dài trước khi cắt, không đọc ngoài buffer.

## Architecture

```cpp
struct Frame { char src, dst, rw; std::string id, data; };
std::string buildFrame(char src, char dst, char rw, std::string_view id, std::string_view data);
std::optional<Frame> parseFrame(std::string_view bytes);
```

Codec: `encodeAngle` (0.01°, s16, 4 hex), `encodeS8`, `decodeAttitude`, `decodeThermal`, `encodeGps`, `encodeUav`.

## Related Code Files

- Create: `libs/topotek/include/topotek/{packet.h,codec.h}`, `libs/topotek/src/{packet.cpp,codec.cpp}`
- Create: `tests/test_packet.cpp`, `tests/test_codec.cpp`

## Implementation Steps

1. Port `crc`, `build`, `parse`, `ang4`, `s8`, `s16`, `decode_att`, `decode_tmp` (`kht30b.py` dòng 41-117).
2. Chép vector mẫu trong `selftest()` (dòng 531-558) thành test C++: `#TPPG2wPTZ0065`, `#TPUD2wREC0A54`, `#tpUG6wGAYEF073288`, gói GPS/UAV nhị phân, gói `GAC`/`GIA`/`TMP` ghi từ máy thật.
3. Thêm test lỗi: gói cụt, sai CRC, len không phải hex, len lớn hơn buffer, góc ngoài s16.
4. Một đối số src cấu hình được (`P` hoặc `U`).

## Success Criteria

- [ ] Mọi vector mẫu khớp từng byte.
- [ ] Test chạy sạch với `-fsanitize=address,undefined`.

## Risk Assessment

- Vector mẫu đến từ 1 máy KHT30B; model khác có thể trả định dạng khác. Phase 5 ghi gói thô để bổ sung test.
