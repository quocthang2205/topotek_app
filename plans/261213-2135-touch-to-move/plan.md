---
title: "Chạm vào video để xoay gimbal (KHY10S90)"
status: in-progress
created: 2026-12-13
---

# Chạm để xoay (touch to move)

Mục tiêu: chạm vào một điểm trên video, gimbal xoay để điểm đó vào giữa hình.

## Đã biết

- `P+`: chạm gửi `gPayloadOnTouch(mode, x, y)` theo khung 1920x1080; PayloadSdk/payload tự xoay. Gimbal Topotek không
  dùng SDK đó.
- PDF SMT/T: `SYC`/`SPC` đặt con trỏ theo pixel lệch tâm (s16, phải và xuống là dương), `SUM` 00/01/02 dừng/xác nhận/
  chọn lại mục tiêu bám. PDF ghi cho gimbal hai cảm biến có tracking. Trên máy này chưa thử; `TRC` đọc ra `01`, chưa
  rõ nghĩa.
- App đã có: lệnh tốc độ `GSM`, lệnh góc (`goTo`), đọc góc `GIC` (đã trả lời trên máy thật), đổi chỗ bấm sang pixel
  khung hình (`VideoWidget::mapToFrame`), nút `Xoay hình 180°`.
- Chưa đo: chiều và đơn vị của `GSM`, lệnh góc, góc nhìn theo mức zoom (`ZOM` đọc 506, đơn vị chưa biết).

## Cách làm

| | Giữ để xoay | Chạm một lần (giống P+) | Bám mục tiêu của gimbal |
|---|---|---|---|
| Hoạt động | giữ trên hình, tốc độ tỉ lệ độ lệch tâm, nhả là dừng | đổi độ lệch pixel ra góc rồi gửi lệnh góc | `SYC`+`SPC`+`SUM` |
| Cần đo | chiều trục | chiều, đơn vị, góc nhìn theo zoom | máy có hỗ trợ không |
| Rủi ro | thấp | sai hiệu chỉnh thì lệch hoặc vọt | chưa rõ, có thể tự chuyển động |

Đề xuất: làm cột 1 trước, rồi cột 2. Cột 3 chỉ thử một buổi.

## Trạng thái (2026-12-13)

Người dùng yêu cầu làm "chạm một lần" ngay. Đã code và test với gimbal giả (`apps/gui/touch-move.{h,cpp}`), bỏ qua
phase 2. Góc nhìn 57° lấy từ thông số bán lại, người dùng chỉnh được trên giao diện; mức zoom nhập tay. Còn lại: thử
trên máy thật (chiều, gimbal có theo lệnh góc không), đo góc nhìn theo zoom để thay số ước lượng.

## Các phase

### 1. Đo chiều trục (máy thật, chờ người dùng cho phép)
- Gimbal cố định, đường quay trống, tháo cánh nếu gắn trên máy bay, sẵn tay tắt nguồn.
- Gửi tốc độ nhỏ từng trục trong 1 s, đọc `GIC` trước và sau, lưu khung hình.
- Ra: bảng chiều yaw/pitch theo hình thấy trên app (tính cả `Xoay hình 180°`), log gốc trong `docs/hardware/`.

### 2. Giữ để xoay
- Nút `Chạm để xoay` dưới video, mặc định tắt. Đang bật thì bấm vào video không gửi `tpoint`.
- `VideoWidget` phát nhấn/kéo/nhả theo tọa độ khung hình; lớp mới `apps/gui/touch-move.{h,cpp}` đổi ra `GSM`.
- Dừng khi: nhả, kéo ra ngoài hình, mất focus, mất video, `STOP`, đóng app.
- Test với gimbal giả: chiều, tỉ lệ, vùng chết, mọi đường dừng, hình xoay 180°, không bật thì không gửi gói.

### 3. Chạm một lần
- Đo pixel dịch chuyển theo góc ở vài mức zoom để có bảng zoom → tiêu cự (pixel). Không lấy từ thông số bán lại.
- Góc lệch = atan(độ lệch pixel / tiêu cự); đích = góc đọc từ `GIC` + góc lệch, trong giới hạn yaw/pitch.
- Không đọc được góc hoặc zoom chưa có trong bảng thì không chuyển động, báo lý do.

### 4. Thử bám mục tiêu (tùy chọn, chờ cho phép)
- Gửi `SYC`/`SPC` rồi `SUM` 01, có `SUM` 00 và `STOP` sẵn. Ghi lại máy phản ứng gì.

## Tiêu chí chấp nhận

Chưa có. Cần người dùng cho: sai số cho phép sau khi chạm (pixel hoặc độ), thời gian xoay tới nơi, mức zoom phải đạt.

## Rủi ro

- Video trễ (Wi-Fi, TCP) làm người dùng chỉnh quá tay ở cách "giữ để xoay".
- Zoom đổi trong lúc đang xoay làm góc tính sai.
- Gimbal đặt ngược hay treo có thể đổi chiều pitch/yaw.

## Câu hỏi mở

- Muốn "giữ để xoay" trước, hay đi thẳng tới "chạm một lần"?
- Tiêu chí chấp nhận là gì?
- Gimbal khi dùng thật treo hay đặt đế xuống?
