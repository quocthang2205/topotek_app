---
phase: 3
title: Transport device layer and fake gimbal
status: completed
priority: P1
effort: ''
dependencies:
  - 2
---

# Phase 3: Transport device layer and fake gimbal

## Overview

Lớp `Gimbal` chứa mọi tính năng, chạy trên UDP, test được không cần thiết bị.

## Requirements

- IP, cổng máy, cổng local cấu hình được. Mặc định `192.168.144.108`, `9003`, `9004`.
- Thread-safe (GUI gọi trong khi telemetry đang về). Bản Python chỉ một luồng.
- Một IO thread duy nhất nhận gói, phân cho: chờ phản hồi (theo ID) và callback telemetry.
- Hành vi đã biết của máy: gửi mỗi gói 2 lần (bỏ bản trùng trong 50 ms), đọc gyro `GIC` trả `GIA`, UDP rơi gói (đọc góc thử 3 lần).
- An toàn: nếu đang `rate`, `zoom`, `focus` mà đối tượng bị hủy thì gửi lệnh dừng. Kết nối không tự gửi lệnh chuyển động.

## Architecture

```cpp
struct Transport { virtual bool send(std::string_view) = 0;
                   virtual std::optional<std::string> receive(std::chrono::milliseconds) = 0; };
class Gimbal {  // sở hữu Transport và IO thread
  std::optional<Frame> request(char dst, std::string_view id, std::string_view data,
                               std::vector<std::string> expect, size_t minLen, Timeout);
  // nhóm lệnh: motion, lens, image, capture, thermal, laser, nav
};
```

`gotoWait`: hỏi góc mỗi 0.2 s; đứng yên (đổi < 0.05°) mà còn lệch quá `tol` thì cộng sai số vào lệnh, tối đa 3 lần, kẹp ±10° quanh đích; timeout 20 s (theo `goto_wait` của Python).

Giới hạn góc mặc định theo Python (yaw -280..280, pitch -30..120), đọc từ file cấu hình. PDF ghi hẹp hơn: xác nhận theo datasheet model trước phase 5.

## Related Code Files

- Create: `libs/topotek/include/topotek/{transport.h,udp_transport.h,gimbal.h}`
- Create: `libs/topotek/src/{udp_transport.cpp,gimbal.cpp,gimbal_motion.cpp,gimbal_lens.cpp,gimbal_image.cpp,gimbal_sensors.cpp}`
- Create: `tools/fake-gimbal/main.cpp`, `tests/test_gimbal.cpp`

## Implementation Steps

1. `UdpTransport` (POSIX socket; tách phần riêng hệ điều hành để thêm Winsock sau).
2. `Gimbal`: IO thread, hàng chờ request, telemetry cache (góc, nhiệt, LRF), log gói thô kèm timestamp.
3. Thêm từng nhóm lệnh theo bảng trong `research/command-inventory.md`.
4. `fake-gimbal`: UDP responder trả gói theo bảng, có tùy chọn rơi gói, lặp gói, trễ.
5. Test với fake-gimbal: timeout, gói trùng, sai CRC, gửi dừng khi hủy, `gotoWait` khi góc thiếu 15%.

## Success Criteria

- [ ] Mỗi lệnh trong bảng có một hàm C++ và test byte gửi ra.
- [ ] Test sạch với ThreadSanitizer.

## Risk Assessment

- Fake gimbal chỉ phản ánh tài liệu, không phải máy. Kết quả test ở đây không được ghi là "đã kiểm trên thiết bị".
- Cổng 9004 bị GroundStation chiếm: báo lỗi rõ.
