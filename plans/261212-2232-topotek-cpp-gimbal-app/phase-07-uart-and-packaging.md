---
phase: 7
title: UART and packaging
status: in-progress
priority: P3
effort: ''
dependencies:
  - 6
---

# Phase 7: UART and packaging

## Overview

Thêm đường serial và đóng gói để chạy trên máy khác.

## Requirements

- UART 115200 8N1, src `U`; CLI có `--serial /dev/ttyUSB0`.
- Đọc theo luồng byte: ghép và tách gói theo trường len, tự đồng bộ lại khi có rác.
- Gói chạy được trên Ubuntu; Windows nếu bạn cần (câu hỏi mở 4).

## Related Code Files

- Create: `libs/topotek/src/serial_transport.cpp`, `tests/test_stream_framer.cpp`
- Modify: `apps/cli/main.cpp`, `apps/gui/main-window.cpp`, `CMakeLists.txt`

## Implementation Steps

1. Stream framer, test với gói bị cắt ngẫu nhiên.
2. `SerialTransport` bằng termios. Quyền cổng (cần sudo, một lần): `sudo usermod -aG dialout $USER`, đăng nhập lại.
3. Chạy lại bộ lệnh phase 5 qua UART; ghi lệnh nào khác UDP.
4. Đóng gói bằng CPack (`.deb` hoặc tar.gz), kiểm trên máy sạch.

## Success Criteria

- [ ] Cùng bộ lệnh chạy qua UART, khác biệt được ghi lại.
- [ ] Gói cài và chạy được trên máy không có source.

## Risk Assessment

- Mức điện áp UART của gimbal: chưa có số liệu, đo hoặc tra datasheet trước khi cắm adapter.
