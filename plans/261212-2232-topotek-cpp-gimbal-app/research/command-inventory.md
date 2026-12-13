# Bảng lệnh Topotek

## Nguồn (đọc ngày 2026-12-12)

| Ký hiệu | Nguồn |
|---|---|
| PY | [topotek-kht30b-control](https://github.com/CinarSamet/topotek-kht30b-control) commit `7b5a3f1`, `kht30b.py` (MIT, thử trên 1 máy KHT30B) |
| AP | `~/Gremsy/ardupilot/libraries/AP_Mount/AP_Mount_Topotek.cpp` commit `c43c50ac75` |
| PDF | Topotek [SHD](https://usaimages.oss-us-west-1.aliyuncs.com/14512/download/protocol/Topotek-SHD-series-Protocol_en20200422.pdf) / [SMT](https://usaimages.oss-us-west-1.aliyuncs.com/14512/download/protocol/Topotek-SMT-series-Protocol_en20200422.pdf) / [T](https://usaimages.oss-us-west-1.aliyuncs.com/14512/download/protocol/Topotek-T-series-Protocol_en20200422.pdf) series, 2020 |
| WIKI | [ArduPilot Topotek Gimbals](https://ardupilot.org/copter/docs/common-topotek-gimbal.html) |

PY ghi dựa trên "UDP&UART Protocol V1.1.3". Tài liệu đó chưa có; PDF ở trên cũ hơn.

## Khung gói

`header(3) src(1) dst(1) len(1|2|4) rw(1) id(3) data CRC(2)`

| Header | Data length | Trường len |
|---|---|---|
| `#TP` | đúng 2 byte | 1 hex |
| `#tp` | 0..15 (khác 2) | 1 hex |
| `#tP` | 16..255 | 2 hex |
| `#Tp` | > 255 | 4 hex |

- CRC = tổng mọi byte từ `#` đến hết data, lấy 8 bit thấp, 2 ký tự hex hoa (PY và AP giống nhau).
- src: `P` (PY, qua UDP), `U` (AP và PDF, qua UART). dst: `G` gimbal, `M` lens, `D` image, `E` phụ trợ.
- Gói `TMP` tự phát không có ký tự rw.
- Lỗi lệnh: máy trả ID `ERE` (PDF).
- UDP: máy nghe cổng 9003 (PY, WIKI); PY bind cổng local 9004. UART: 115200 8N1 (PDF, WIKI).
- Video: `rtsp://192.168.144.108:554/stream=0` 1080p, `stream=1` 640x360 (đo trên máy thật; WIKI ghi 480p) (WIKI).

## Lệnh (45 subcommand của PY)

Cột "KHT30B" lấy từ README của PY, không phải máy của bạn. OK = tác giả đã thử; Không = không thấy tác dụng; Chưa = chưa thử; - = README không ghi.

### Gimbal (dst `G`)

| Lệnh | Gói: rw ID data | KHT30B |
|---|---|---|
| `attitude` | r `GIC` 00 (gyro, trả `GIA`); r `GAC` 00 (encoder). data: yaw, pitch, roll, mỗi giá trị 4 hex s16, 0.01° | OK |
| `watch` | w `GIA` 01/00, w `GAA` 01/00, khoảng 10 Hz | - |
| `stop` / `home` / `down90` | w `PTZ` 00 / 05 / 0A | OK / OK / - |
| `ymode` | w `PTZ` 06 lock, 07 follow, 08 đổi | Chưa |
| `calibrate` | w `PTZ` 09 | Chưa |
| `goto` | w `GIM` (gyro) hoặc `GAM` (encoder): yaw4 spd2 pitch4 spd2; `--wait` bù sai số | OK |
| `yaw` / `pitch` | w `GIY`,`GIP` hoặc `GAY`,`GAP`: angle4 spd2 (thư viện có cả roll `GIR`/`GAR`, CLI không mở) | - |
| `bench` | `home` + nhiều lần `goto --wait`, thống kê sai số | - |
| `rate` | w `GSM` yaw2 pitch2 (s8, -99..99), dừng bằng `PTZ` 00 | OK |
| `motor` | w `GMS` 01/00 | OK |

### Lens (dst `M`)

| Lệnh | Gói | KHT30B |
|---|---|---|
| `zoom` | w `ZMC` 00 dừng, 01 ra, 02 vào | OK |
| `focus` | w `FCC` 00, 01, 02, 10 auto, 11 manual | Không |
| `zoompos` | r `ZOM` -> s16 | Đọc OK |
| `focuspos` | r `FOC` -> s16 | Chưa |
| `zfp` | w `ZFP` zoom4 focus4 (`NNNN` = giữ) | Chưa |
| `mag` | r `ZMP` (3 số, 0.1x); w `MUL` 4 số | Đọc không theo zoom thật; ghi Không |
| `aperture` | w `APC` 00/01/02 | Chưa |

### Image / hệ thống (dst `D`)

| Lệnh | Gói | KHT30B |
|---|---|---|
| `pip` | w `PIP` 00..03, 0A | OK |
| `palette` | w `IMG` 00..0B, 0A | OK |
| `day` / `night` | w `IRC` 00 / 01 | OK |
| `rec` | w `REC` 00/01/0A; phản hồi `11`+8 hex số file | OK |
| `snap` | w `CAP` 01/02/03/05 | OK |
| `rotate` | w `ROT` 00/02 | Không |
| `res` | w `VID` target,res (0 record, 1 photo, 2 rtsp) | OK |
| `codec` | w `ENT` stream, 0 h264 / 1 h265 | OK |
| `bitrate` | w `BIT` `K`+5 số kbps hoặc `0N0000` Mbps | Chưa (đọc lại ra `K0`) |
| `dzoom` | w `DZM` cam+`0F`+3 số, hoặc cam+0A..0E; r `DZM` | Không |
| `fog` | w `DFG` mode + 2 hex | Chưa |
| `sd` | r `SDC` 00 còn trống, 01 tổng (5 hex MB) | OK |
| `synctime` | w `UTC` HHMMSSDDMMYY, hoặc `TIM` YYYYMMDDHHMMSS | Chưa |
| `trange` | w `TMR` 00/01 | Chưa |
| `temps` | gói `TMP` tự phát, 22 hex: max, min (kèm tọa độ), tâm; 0.1 °C | OK |
| `tpoint` | r `TMP` x3 y3 w2 h2; trả 14 ký tự | Chưa |
| `gps` | w `GPS` nhị phân 14 byte LE: heading s16 0.01°, lon/lat s32 1e-7, alt s32 mm | Không |
| `uav` | w `UAV` nhị phân 10 byte LE: yaw, pitch, roll, speed, track (0.01) | Không |
| `gpstext` | w `LON`, `LAT` (độ + phút), `ALT`, `AZI` | Chưa |

### Laser (dst `E`) và tiện ích

| Lệnh | Gói | KHT30B |
|---|---|---|
| `lrf` | w `LRF` 00 stop, 01 enable, 02 single, 03 cont; đọc `LRF`, `LON`, `LAT` | OK |
| `info` | đọc `VSN`(D, M), `VER`, `ROT`, `VID`, `BIT`, `PIP`, `IMG`, `DZM`, `DFG`, `MUL`, `ZOM`, `FOC`, `GMS`, `GAA`, `GIA`, `REC`, `SDC` | - |
| `read` | đọc ID bất kỳ | - |
| `raw` | `#TPP` + text + CRC | - |
| `selftest` | so vector mẫu, không cần thiết bị | - |

## Chỗ các nguồn lệch nhau (phải đo, không chọn theo đoán)

| # | Điểm | PY | AP / PDF |
|---|---|---|---|
| 1 | Đơn vị tốc độ (`rate`, `goto`) | 1 °/s | PDF: 0.1 °/s; comment AP cũng ghi 0.1 °/s cho lệnh góc |
| 2 | Chiều pitch dương | xuống | PDF: lên; AP đảo dấu trước khi gửi (`-angle_rad.pitch`) |
| 3 | `PTZ` 06 / 07 | lock / follow | AP: lock / follow; PDF SHD: bảng ghi 06 Follow, 07 Lock |
| 4 | Lệnh rate | `GSM` | PDF: `GSM`; AP: `YPR` |
| 5 | src | `P` | AP, PDF: `U` |
| 6 | Giới hạn góc | yaw -280..280, pitch -30..120 (KHT30B) | PDF: yaw ±150, pitch ±90; AP kẹp yaw ±180, pitch ±90 |
| 7 | ID đọc tên model | không có | AP: `PA2` |
| 8 | `ZMC` 01 / 02 | 01 ra, 02 vào | PDF T/SMT: 01 vào, 02 ra. Thư viện C++ đang theo PY |
| 9 | Địa chỉ đích của `LRF` | `E` | AP: `M`. Nếu sai địa chỉ thì `LRF 00` không tắt được laser: kiểm trước khi phát |
| 10 | Nhiệt độ âm trong gói `TMP` 22 ký tự | đọc không dấu | PDF SHD mô tả bù hai cho gói `TMP` đọc theo điểm; gói 22 ký tự chưa rõ (giả thuyết) |

## Có trong AP/PDF nhưng PY không có (ngoài phạm vi)

Tracking (`LOC`, `TRC`), `AWB`, `ISO`, `EVS`, menu `MNU`, `SWH`, chỉnh tốc độ từng trục `GSY/GSP/GSR`.
