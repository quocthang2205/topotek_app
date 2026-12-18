# Làm lại tracking theo gimbal_tracking_math_plan.md

Nguồn: `~/Downloads/gimbal_tracking_math_plan.md`. HEAD 56f6784 + thay đổi chưa commit. Sao lưu trước khi sửa:
`plans/261216-2252-tracking-math-rework/backup-before-rework.tar.gz`. Chỉ gimbal giả + mô phỏng, chưa chạy máy thật.

## Kết luận
- Code xong, build sạch. ctest 41/42; fail: `test_track_closed_loop` (zoom/FOV sai x2 gây dao động).
- So luật cũ (mô phỏng 1 trục): zoom đúng, vật 10°/s: sai số TB 1,59° so với 2,19°. Vật đứng yên: chậm hơn chút
  (0,87° so với 0,72°). FOV sai x2: kém hơn rõ (3,3° so với 0,3°).

## Đã làm (theo bước trong tài liệu)
- B1, B2, B3: `apps/gui/track-math.h` (SO(3), tia nhìn, sai số LOS, Jacobian yaw/pitch giảm chấn).
- B4.2: `track-estimator.{h,cpp}` (lịch sử góc, Kalman hướng trong hệ thế giới, gating, bù trễ, coast).
- B6, B7.1: `track-control.{h,cpp}` (vùng chết có trễ, FF 0,5 lọc 3 s + PI, giới hạn gia tốc/jerk, nhìn đón).
- Nối: `track-session.{h,cpp}`, `track-target.cpp`; giữ bộ bám ảnh OpenCV.

## Không làm
B4.1 MEKF, B5 động lực học, B7.2-7.4 (vòng SO(3), ESO, mô-men, FOC), B8 chứng minh Lyapunov, mô phỏng plant: app chỉ
gửi được tốc độ (GSM) và đọc góc (GIC). B4.2 biến thể 3D: không có khoảng cách. Khử méo ống kính: không có hệ số.
IBVS (L_omega): tài liệu để là phương án thay thế. Roll coi là 0 (chiều chưa kiểm).

## Codex (tester, 2 vòng)
- Vòng 1: góc đọc cũ vẫn quay (đã sửa); trễ 0,8 s lắc (đã sửa, vọt 18,2° còn 0,8°); FF làm sai số cuối tăng.
- Vòng 2: thay assertion FF cũ (cả hai số nằm trong vùng chết). Assertion mới chỉ chứng minh FF có phát lệnh, không
  chứng minh giảm sai số. Thêm kịch bản x2, còn fail. Fake gimbal "mất góc" trả ERE: đã sửa thành im lặng.

## Dao động khi nhập sai (mô phỏng, số lần đảo chiều ở 5 s cuối)
| Kịch bản | FF bật | FF tắt |
|---|---|---|
| vật chạy, FOV x2 | 5 | 0 |
| FOV x2 + trễ lệch 0,7 s | 1 (±22°) | 2 (±22°) |
| zoom x0,5 + trễ lệch 0,7 s | 3 | 0, lệch cuối 9,6° |

## Câu hỏi mở
- `bù vận tốc vật` mặc định bật hay tắt?
- Độ trễ hình thật, đơn vị GSM, chiều góc yaw/pitch: chưa đo.
- Hằng số lọc, vùng chết, gia tốc: tự chọn, chưa hiệu chỉnh.
