---
phase: 4
title: CLI parity
status: completed
priority: P1
effort: ''
dependencies:
  - 3
---

# Phase 4: CLI parity

## Overview

`topotek-cli` có đủ 45 subcommand, cùng tên và tham số với bản Python.

## Requirements

- Cờ chung: `--json`, `-v`, `--force`, `--ip`, `--port`; thêm `--log <file>` (gói thô) và `--dry-run` (in gói, không mở socket).
- Biến môi trường `KHT_IP`, `KHT_PORT` như bản Python.
- Mã thoát khác 0 khi không có phản hồi hoặc sai tham số.
- Ctrl+C / SIGTERM khi đang chuyển động: gửi dừng rồi mới thoát.
- `calibrate` bắt buộc `--yes`.

## Related Code Files

- Create: `apps/cli/{main.cpp,commands-motion.cpp,commands-lens.cpp,commands-image.cpp,commands-sensors.cpp}`
- Create: `tests/test_cli.sh`

## Implementation Steps

1. Khai báo subcommand bằng CLI11, chia file theo nhóm lệnh.
2. `info`, `watch`, `bench`, `read`, `raw`, `selftest` như bản Python.
3. So chéo: với mỗi subcommand, so byte của `--dry-run` với gói mà `build()` Python tạo ra theo bảng lệnh.
4. Viết README: ví dụ lệnh, lệnh nào làm gimbal chuyển động.

## Success Criteria

- [ ] 45/45 subcommand chạy được với fake-gimbal.
- [ ] `--dry-run` không gửi gói nào (kiểm bằng fake-gimbal không nhận gì).

## Risk Assessment

- Người dùng tưởng lệnh đã chạy trong khi máy bỏ qua: lệnh ghi có ID đọc lại được thì đọc lại và in giá trị.
