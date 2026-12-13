# Kiểm trên gimbal thật

## Hồ sơ

| Mục | Giá trị |
|---|---|
| Ngày, giờ | 2026-12-13 00:25 (Asia/Saigon) |
| Người chạy | chủ máy, bằng `topotek-cli --log` |
| Gói thô | `docs/hardware/2026-12-13-attitude-info-udp.log` (bản chép của `packets.log`) |
| Lệnh | `attitude` (2 lần), `info` (1 lần) |
| Đường truyền | UDP tới `192.168.144.108`, src `P` |
| Model, serial gimbal | chưa có số liệu (chưa đọc `PA2`; chuỗi `VER` bên dưới chưa giải nghĩa) |
| Firmware | `VSN` (D) = `33k`, `VER` = `B0100424355097` |
| Commit tool | chưa có (chưa commit) |
| Nguồn cấp | chưa có số liệu |

## Đã xác định (chỉ lệnh đọc, n = 1 trừ `attitude` n = 2)

| Lệnh đọc | Trả lời | Giải mã |
|---|---|---|
| `GIC` (gyro) lần 1 / 2 | `GIA 000000000000` / `GIA 00000C3FFFFE` | yaw 0.00, pitch 0.00, roll 0.00 / yaw 0.00, pitch 31.35, roll -0.02 |
| `GAC` (encoder) lần 1 / 2 | `FFE6FFE600C3` / `00000BFD00A9` | yaw -0.26, pitch -0.26, roll 1.95 / yaw 0.00, pitch 30.69, roll 1.69 |
| `ZOM`, `FOC` | `01FA`, `0038` | 506, 56 (đơn vị chưa biết) |
| `GMS` | `01` | motor bật |
| `GIA`, `GAA`, `REC` | `00` | không phát góc định kỳ, không quay phim |
| `ROT`, `VID`, `BIT`, `PIP` | `02`, `00`, `12`, `01000303` | chưa giải nghĩa |
| `DZM`, `DFG` | `0000`, `220` | chưa giải nghĩa |
| `SDC` 00, 01 | `NNNNN` | không đọc được dung lượng thẻ |
| `IMG` | gói trả lời giống hệt gói hỏi (không đổi chỗ địa chỉ) | chưa rõ là echo hay trả lời |
| `MUL`, `VSN` (M) | không có trả lời | |

- UDP với src `P` được máy trả lời. src `U` chưa thử.
- Video RTSP: `stream=0` H.264 1920x1080, `stream=1` H.264 640x360 (đo bằng `ffprobe`).

## Chưa có số liệu

- Mọi lệnh ghi: chuyển động, ống kính, ảnh, quay/chụp, laser, GPS/UAV, calibrate, motor.
- Đơn vị tốc độ, chiều yaw, `PTZ` 06/07, `ZMC` 01/02, giới hạn góc.
- `temps`, `PA2`.

## Câu hỏi mở

- Lần đọc 2 (pitch +31°): camera đang **chúi xuống hay ngẩng lên**? Trả lời được thì chốt chiều pitch mà không cần quay gimbal.
- Pitch đổi từ 0° sang 31° giữa hai lần đọc (cách 5 s) và log không có lệnh chuyển động: bạn xoay tay, hay điều khiển bằng phần mềm khác?

## Dò chỉ đọc 2026-12-13 17:16 (giờ VN)

- Công cụ: `tools/read-only-probe/read_only_probe.py` (chỉ dựng được gói bit `r`), UDP, src `P`, mỗi câu tối đa 2 lần
  gửi, chờ 0,7 s. Chưa có commit.
- Log gốc: `docs/hardware/2026-12-13-read-only-probe-udp.log`.
- DUT: `192.168.144.108`, `PA2` = `01004V100`, `VER` = `B0100424355097`, `VSN`(G) = `M03310`, `VSN`(D) = `33k`.
- Nhãn trên máy (ảnh người dùng gửi 2026-12-13): model **KHY10S90**, mã vạch `B0100424355097`. Số này trùng câu trả
  lời `VER`, nên `VER` là serial, không phải phiên bản firmware (các dòng trên ghi `VER` là firmware: đọc lại theo đây).
  ArduPilot coi `VSN` là phiên bản firmware.
- Cổng trên nắp: Ethernet (TX±, RX±), UART (RX, TX), S.BUS, GND, thêm một cụm TX±/RX±, USB, HDMI, GND/VIN.

| Trả dữ liệu | Giá trị |
|---|---|
| `GIC` (trả bằng ID `GIA`) | yaw -3,07, pitch 0,00, roll -0,02 |
| `GAC`, `GAA` | 0 |
| `GMS` (G) | 01 |
| `ZOM`, `FOC` (M) | `01FA` (506), `0038` (56) |
| `PIP` (D) | `01000103` (8 ký tự; PDF SHD 2020 mô tả 2 ký tự) |
| `DZM`, `DFG` (D) | `0000`, `10C` |
| `SDC` (D) | `NNNNN` |
| `VID`, `ROT`, `REC`, `SWH`, `TRC` | 00, 00, 00, 00, 01 |

- Chỉ trả lại nguyên gói hỏi: `IMG`, `AWB`, `EVS`, `ISO`, `PIC`, `MUL` (đều ở D).
- Không trả lời: `TMP`, `BIT` (D); `VSN`, `MUL` (M); `VSN`, `IMG`, `DZM` (E).
- Không hỏi `LRF`.
- Cổng TCP mở: 554 (RTSP, `rtsp server 4.0`), 23 (chưa đăng nhập, chưa thử). 80, 8080, 22 đóng.
- Video `stream=0`: H.264 1920x1080, 30 fps.

Thông số KHY10S90 theo trang bán lại (không phải datasheet hãng): camera 10x, 1/2.8" 2 MP, 1080p30, chỉ ảnh thường;
yaw ±280°, pitch -45..120°, roll ±45°; nguồn 3S-6S. Không thấy nhắc camera nhiệt hay laser, khớp với việc `TMP` và địa
chỉ `E` không trả lời. Nguồn: <https://rcdrone.top/products/topotek-khy10s90-drone-gimbal-camera>.
Dấu của pitch so với khoảng -45..120°: chưa đo.

`SDC` = `NNNNN` theo PDF SHD là **chưa cắm thẻ TF**.

2026-12-13 19:13: người dùng báo hình bị ngược. Đọc `ROT` = `00`, khung hình lấy từ `stream=0` bị ngược (chữ OSD
`1.0x` vẫn xuôi). Luồng này giờ là HEVC 1920x1080, lần đo 17:16 là H.264; chưa rõ vì sao đổi. `stream=1` không lấy được
hình (1 lần ffmpeg, 1 lần ffprobe). Chưa thử ghi `ROT` 02.

## Luồng video bị vỡ (2026-12-13 21:21)

Điều kiện: KHY10S90 `B0100424355097`, `stream=0` H.265 Main 1920x1080 30 fps, laptop qua Wi-Fi 2.4 GHz (kênh 2,
link 130 Mbit/s), `rtspsrc latency=200`, mỗi lượt 40 s, app vẫn đang xem cùng luồng (đường Wi-Fi tải hai luồng).
Đếm bằng jitter buffer của GStreamer và cờ DISCONT sau `rtph265depay`.

| Lượt | Gói RTP mất / nhận | Khung bị đứt | Mbit/s |
|---|---|---|---|
| UDP 1 | 34 / 145297 | 10 / 1218 | 40.3 |
| TCP 1 | 0 / 145791 | 0 / 1231 | 40.8 |
| UDP 2 | 9 / 145400 | 4 / 1230 | 40.7 |
| TCP 2 | 0 / 144956 | 0 / 1238 | 40.9 |

`RcvbufErrors` = 0 ở mọi lượt, nên gói không rơi do bộ đệm UDP của máy. App đã chuyển sang TCP. Chưa đo: độ trễ,
chạy lâu, chỉ một luồng, cắm cáp.

## Lệnh camera (2026-12-13 22:05)

KHY10S90, gửi từng gói, chụp một khung `stream=0` sau 3 s rồi so màu trung bình. Cảnh có người cử động nên sai lệch
vài đơn vị là nhiễu. Log gói: `docs/hardware/2026-12-13-camera-settings-test*.log`.

| Lệnh | Địa chỉ nguồn | Trả lời | Hình |
|---|---|---|---|
| `AWB` 02, 05, 00, 22 | `P` và `U` (22 chỉ `U`) | dội nguyên gói | không đổi |
| `EVS` 06 (+3), 00 (-3, chỉ `P`), 03 | `P` và `U` | dội nguyên gói | độ sáng không đổi |
| `MNU` 06 | `P` và `U` | dội nguyên gói | không có menu |
| `IRC` 01 / 00 (đối chứng) | `P` | không có | đen trắng / có màu lại |

Kết luận cho máy này (n = 1 mỗi lệnh): `IRC` có tác dụng; `AWB`, `EVS`, `MNU` không thấy tác dụng. `PIC`, `VID` chưa
thử vì không đọc được giá trị cũ. Chữ OSD `533.0m` đã có từ khung đầu, chưa rõ nguồn. Người dùng
xác nhận đầu camera không có laser, nên đây không phải số đo của LRF trên máy.

Thử thêm lệnh bước `AWB` 0A / 0B (22:2x, log `*-awb-step.log`, `*-awb-repeat.log`): trong lượt đầu, sau chuỗi bước rồi
`AWB` 00, tỉ lệ đỏ/xanh dương đổi từ 1.83 xuống 1.09. Lượt lặp lại, `02`, `05`, `0A`, `00` đều không đổi (0.97-1.02);
lúc đó người trong khung đã đổi chỗ. Chưa chứng minh được lệnh nào làm đổi màu; khả năng là cân bằng trắng tự động
của camera phản ứng theo cảnh (giả thuyết). Muốn chốt cần cảnh đứng yên.

PDF SHD ghi số trong `TMP` là số bù hai (`EC78` = -50,00 °C); thư viện đang đọc không dấu. Máy này không trả `TMP`.
