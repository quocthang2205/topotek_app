---
phase: 6
title: Qt GUI and RTSP video
status: in-progress
priority: P2
effort: ''
dependencies:
  - 5
---

# Phase 6: Qt GUI and RTSP video

## Overview

GUI Qt Widgets có video RTSP và điều khiển cho mọi tính năng.

## Requirements

- Qt 5.15 (đang có trên máy), viết tương thích Qt 6. X11.
- Video qua GStreamer `appsink` -> `QImage`; `stream=0` hoặc `stream=1`. Mất video không làm mất điều khiển.
- UI không bị đứng: lệnh có chờ phản hồi (`gotoWait`, `lrf`, `info`) chạy ngoài UI thread.
- Nút giữ để chuyển động (rate, zoom, focus): nhả nút, mất focus, đóng cửa sổ đều gửi dừng.
- Hỏi xác nhận trước `calibrate`, `motor off`, laser liên tục.

## Architecture

| Tab | Tính năng |
|---|---|
| Gimbal | joystick rate, goto, home, down90, stop, motor, yaw mode, calibrate, góc trực tiếp |
| Lens | zoom, focus, zfp, aperture, mag, dzoom |
| Image | pip, palette, day/night, fog, rotate, res, codec, bitrate |
| Capture | rec, snap, sd |
| Thermal / Laser | temps, trange, tpoint (bấm lên video), lrf |
| Nav | gps, gpstext, uav, synctime |
| Diagnostics | info, read, raw, watch, bench, log gói |

Lệnh mà hồ sơ khả năng ghi "không tác dụng" thì làm mờ kèm chú thích.

## Related Code Files

- Create: `apps/gui/{main.cpp,main-window.*,video-widget.*,gimbal-controller.*}`, `apps/gui/panels/*`

## Implementation Steps

1. `gimbal-controller`: đổi callback của thư viện thành Qt signal.
2. `video-widget`: pipeline GStreamer, tự nối lại.
3. Từng panel theo bảng trên.
4. Quy đổi tọa độ bấm trên video sang tọa độ `tpoint` theo độ phân giải thật (chưa có số liệu hệ tọa độ, đo trước).
5. Kiểm trên máy thật: mọi nút, nhả nút là dừng, rút dây mạng giữa lúc đang quay.

## Success Criteria

- [ ] Mỗi lệnh trong bảng gọi được từ GUI.
- [ ] Nhả nút/đóng app thì gimbal dừng (kiểm trên máy).

## Risk Assessment

- Rút dây khi đang `rate`: lệnh dừng không tới được máy. Đo xem máy có tự dừng không; ghi rõ trong README.
- Độ trễ video: chưa có số liệu, chỉnh `latency` sau khi đo.
