---
phase: 5
title: Hardware verification
status: in-progress
priority: P1
effort: ''
dependencies:
  - 4
---

# Phase 5: Hardware verification

## Overview

Chạy từng lệnh trên gimbal thật, chốt 7 điểm lệch, lập hồ sơ khả năng theo model.

## Requirements

- Hỏi và được đồng ý trước khi cấp điện, quay motor, ghi cấu hình lên máy.
- Gimbal cố định chắc, đường quay thông thoáng, không chĩa laser vào người hay mặt phản xạ.
- Hồ sơ: model, serial, firmware (`VSN`, `VER`), commit tool, nguồn, ngày, n, file log gói thô.
- Đấu nối theo manual MINI 10P (nếu đúng loại): nguồn 3S-6S, PC đặt IP cùng dải, ví dụ `192.168.144.20`. Đóng GroundStation.

## Implementation Steps

1. Chỉ đọc: ping, `info`, `PA2` (tên model), `attitude`, `zoompos`, `sd`, `temps`.
2. Ghi giá trị cũ của mọi cấu hình đọc được (`VID`, `BIT`, `PIP`, `IMG`, `ROT`, `DFG`...), rồi mới thử lệnh ghi và khôi phục.
3. Chuyển động, góc nhỏ và tốc độ thấp trước:
   - đơn vị tốc độ: gửi `rate` cố định trong thời gian đo được, lấy hiệu góc encoder;
   - chiều yaw, pitch: quan sát và đọc encoder;
   - `PTZ` 06/07: xoay đế, xem gimbal giữ hướng hay đi theo;
   - `GSM` so với `YPR`; sai số yaw chế độ gyro (PY ghi thiếu 12-17 %).
4. src `P` và `U` qua UDP.
5. Ống kính, ảnh, quay/chụp, laser, GPS/UAV.
6. Lệnh không có tác dụng: trước khi ghi "không hỗ trợ", loại trừ lỗi tool (so gói với GroundStation bằng `tcpdump`, cần sudo; hoặc chạy cùng lệnh bằng bản Python) và rơi gói.
7. Ghi kết quả vào `docs/hardware-verification.md` và `config/capability-<model>.json`; thêm gói thô thành test.

## Success Criteria

- [ ] 45 lệnh đều có trạng thái: chạy / không tác dụng / chưa thử (kèm lý do).
- [ ] 7 điểm lệch trong bảng lệnh có số đo, n >= 5 cho phép đo tốc độ và góc (đề xuất, bạn chốt).
- [ ] Tiêu chí chấp nhận độ chính xác góc: để trống đến khi bạn đưa.

## Risk Assessment

- Đơn vị tốc độ sai 10 lần: bắt đầu bằng giá trị nhỏ.
- Giới hạn góc chưa đúng model: không quét tới biên khi chưa có datasheet.
- `calibrate` và `motor off` (gimbal mềm, có thể rơi đập): chạy riêng, khi gimbal được đỡ.
