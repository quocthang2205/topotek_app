---
title: Ứng dụng C++ điều khiển gimbal Topotek
description: >-
  Port toàn bộ lệnh của thư viện Python kht30b sang C++: thư viện lõi, CLI, GUI
  Qt có video
status: in-progress
priority: P2
branch: master
tags:
  - topotek
  - gimbal
  - cpp
  - qt
blockedBy: []
blocks: []
created: '2026-12-12T15:36:05.634Z'
createdBy: 'ck:plan'
source: skill
---

# Ứng dụng C++ điều khiển gimbal Topotek

## Overview

Viết lại bằng C++ toàn bộ 45 subcommand của `topotek-kht30b-control`: thư viện lõi, CLI, GUI Qt. UDP trước, UART sau.

Bảng lệnh, nguồn và chỗ lệch nhau: [research/command-inventory.md](./research/command-inventory.md).

## Quyết định đã chốt (2026-12-12)

- Phạm vi tính năng = thư viện Python kht30b.
- C++; thư viện lõi + CLI + GUI Qt.
- UDP trước, UART sau.

## Giả định khi chạy tự động (chưa được bạn xác nhận, đổi được)

- Người dùng yêu cầu chạy hết các phase không hỏi (2026-12-12). Không bao gồm cấp điện, quay motor, ghi cấu hình lên gimbal: phase 5 và các mục kiểm trên máy thật giữ trạng thái chưa làm.
- Model mặc định: KHT30B. Tracking: ngoài phạm vi. Đích chạy: Ubuntu x86.
- CLI không dùng CLI11 và nlohmann-json (chưa cài, `sudo` cần mật khẩu): tự viết phần đọc tham số và xuất JSON.
- Chưa commit.

## Trạng thái (2026-12-13)

- Phase 1-4: xong.
- Phase 5: mới có phần chỉ đọc (`docs/hardware-verification.md`). Lệnh ghi, chuyển động, laser: chưa làm.
- Phase 6: phần mềm xong; video đã nhận khung từ camera thật; điều khiển bằng GUI chưa kiểm trên máy.
- Phase 7: UART và gói `.deb`/tar.gz xong phần mềm; UART chỉ thử bằng pseudo-terminal, gói chưa cài trên máy sạch.
- Đã test độc lập và soát code, sửa các lỗi tìm được. 30/30 CTest pass. Phần sửa sau soát chưa được soát lại.
- GUI khác phase 6: nút không bị làm mờ theo hồ sơ khả năng (chưa có hồ sơ), chỉ có tooltip.
- Chưa commit.

## Phases

| Phase | Name | Status |
|-------|------|--------|
| 1 | [Scope and project skeleton](./phase-01-scope-and-project-skeleton.md) | Completed |
| 2 | [Protocol core](./phase-02-protocol-core.md) | Completed |
| 3 | [Transport device layer and fake gimbal](./phase-03-transport-device-layer-and-fake-gimbal.md) | Completed |
| 4 | [CLI parity](./phase-04-cli-parity.md) | Completed |
| 5 | [Hardware verification](./phase-05-hardware-verification.md) | In Progress |
| 6 | [Qt GUI and RTSP video](./phase-06-qt-gui-and-rtsp-video.md) | In Progress |
| 7 | [UART and packaging](./phase-07-uart-and-packaging.md) | In Progress |

Thứ tự tuần tự 1 -> 7. Phase 1-4 không cần gimbal. Phase 5 đặt trước GUI để chốt đơn vị và chiều quay trước khi gắn vào nút bấm.

## Kiến trúc

```
apps/cli ─┐
          ├─> Gimbal (lệnh, hỏi-đáp, telemetry) ─> Packet/Codec (thuần, không IO)
apps/gui ─┘          │
                     └─> Transport: UdpTransport | SerialTransport
apps/gui ─> GStreamer (RTSP, độc lập với kênh điều khiển)
```

## Dependencies

Không có plan khác trong project.

## Câu hỏi mở

1. Model gimbal của bạn là gì (KHT30B hay MINI khác)? Trạng thái "đã thử" trong bảng lệnh chỉ đúng cho 1 máy KHT30B.
2. Có xin được Topotek tài liệu "UDP&UART Protocol" V1.1.3 trở lên không?
3. Có cần tracking (`LOC`/`TRC`) không? Thư viện Python không có, driver ArduPilot có.
4. App chạy trên đâu ngoài Ubuntu x86: Windows, Jetson?
