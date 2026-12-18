# topotek_app

Thư viện C++17 điều khiển gimbal Topotek qua UDP hoặc UART, port từ `kht30b.py` (xem `NOTICE`).
Có CLI `topotek-cli` (47 lệnh con) và GUI Qt `topotek-gui`. **Chưa kiểm điều khiển trên gimbal thật**: mọi test chạy với
mock, fake gimbal hoặc video tổng hợp. Video: pipeline của GUI đã nhận được khung hình từ camera ở
`192.168.144.108` (`stream=0` và `stream=1`, 2026-12-13); chưa đo độ trễ và chưa chạy lâu.
**Đường serial chưa thử trên phần cứng**: mới chạy với pseudo-terminal và gimbal giả.

## Cài từ gói (Ubuntu 24.04 x86_64)

Gói gồm `topotek-cli`, `topotek-gui`, README và `NOTICE`. Chưa thử cài trên máy sạch.

```sh
# .deb: kéo theo Qt, GStreamer và plugin (cần sudo, chạy ở máy dùng app)
sudo apt install ./topotek-gimbal_0.1.0_amd64.deb
topotek-cli selftest        # mong đợi dòng cuối: ALL PASSED

# .tar.gz: không cần sudo, nhưng phụ thuộc phải có sẵn trên máy
tar -xzf topotek-gimbal-0.1.0-Linux-x86_64.tar.gz
topotek-gimbal-0.1.0-Linux-x86_64/bin/topotek-cli selftest
```

Tạo gói từ source: `cmake -S . -B build && cmake --build build -j && cmake --build build --target package`,
hai file nằm trong thư mục build.

## Điều khiển qua serial (UART 115200 8N1)

Mức điện áp UART của gimbal: **chưa có số liệu**. Tra datasheet hoặc đo trước khi cắm adapter.

Quyền mở cổng, làm một lần, người dùng tự chạy trên máy cắm adapter (cần sudo):

```sh
sudo usermod -aG dialout "$USER"     # rồi đăng xuất, đăng nhập lại
id -nG | grep -w dialout             # mong đợi: dòng nhóm có dialout
```

Xác định đúng cổng trước khi chạy (`ls -l /dev/serial/by-id/`): `/dev/ttyUSB0` hay `/dev/ttyACM0` có thể là
flight controller. Đóng phần mềm khác đang dùng cổng đó.

```sh
topotek-cli --serial /dev/ttyUSB0 --dry-run attitude   # in gói (src U), không mở cổng
topotek-cli --serial /dev/ttyUSB0 attitude
```

- Gói gửi đi mang địa chỉ nguồn `U` (UDP dùng `P`). `--serial` không đi cùng `--ip`, `--port`, `--local-port`.
- Tốc độ cố định 115200; không có `--baud`.
- Luồng byte được cắt thành gói theo trường độ dài; rác và gói cụt bị bỏ qua. CRC của giao thức chỉ 8 bit
  nên trên đường nhiễu vẫn có khả năng nhỏ một gói hỏng lọt qua.
- GUI: chọn `Serial` ở thanh kết nối và nhập đường dẫn cổng (không điền sẵn). Ô IP vẫn dùng cho video.

## Build và test (không cần thiết bị, không cần sudo)

```sh
cmake -S . -B build
cmake --build build -j
CTEST_OUTPUT_ON_FAILURE=1 cmake --build build --target test

# AddressSanitizer + UBSan
cmake -S . -B build-asan -DTOPOTEK_SANITIZE=address,undefined
cmake --build build-asan -j && cmake --build build-asan --target test

# ThreadSanitizer. Kernel mới dùng ASLR mà TSan của g++ 13 không chịu được, nên cần setarch -R.
cmake -S . -B build-tsan -DTOPOTEK_SANITIZE=thread
cmake --build build-tsan -j && setarch "$(uname -m)" -R cmake --build build-tsan --target test
```

Dưới ThreadSanitizer các test GUI bị tắt (ctest liệt kê `Not Run`): Qt và GStreamer của hệ thống không
được instrument nên TSan báo race giả. Luồng của GUI vì vậy **chưa được TSan kiểm**. Dưới AddressSanitizer,
leak 368 byte của plugin `offscreen` của Qt được bỏ qua bằng `tests/lsan-qt-offscreen.supp`.

## Thư mục

- `libs/topotek`: thư viện (gói, codec, transport UDP và serial, lớp `Gimbal`).
- `tools/fake-gimbal`: gimbal giả, chỉ nghe `127.0.0.1` (`fake-gimbal --help` in cú pháp).
- `tests`: chạy bằng CTest.
- `apps/cli`: `topotek-cli`. `apps/gui`: `topotek-gui`. CMake gốc tự thêm thư mục có `CMakeLists.txt`.

## topotek-gui

Cần Qt Widgets 5.15 (mã viết để build được cả với Qt 6, **chưa thử build Qt 6**) và GStreamer
(`gstreamer-1.0`, `gstreamer-app-1.0`, `gstreamer-video-1.0`, plugin `rtsp`, bộ giải mã H.264/H.265).
Thiếu Qt hoặc GStreamer thì CMake in `topotek-gui skipped` và vẫn build phần còn lại.

```sh
cmake -S . -B build && cmake --build build -j
build/apps/gui/topotek-gui        # trên máy tính có X11, không cần sudo

# Thử không cần thiết bị: chạy fake-gimbal ở terminal khác, sửa ô IP thành 127.0.0.1, ô local thành 0
```

Mở lên thì app **chưa gửi gì**. Bấm `Kết nối` chỉ mở socket (mặc định `192.168.144.108`, cổng 9003,
local 9004, sửa được), hoặc mở cổng serial; gói đầu tiên chỉ đi khi bấm một lệnh. Video chỉ chạy khi bấm
`Video 1080p` / `Video 640x360` (`rtsp://<IP>:554/stream=0` và `stream=1`); video lỗi thì tự thử lại và không
ảnh hưởng điều khiển. App nhận video qua TCP: đo ngày 2026-12-13 qua Wi-Fi,
luồng 1080p cỡ 40 Mbit/s đi UDP bị mất gói và vỡ hình, đi TCP thì không. Đổi lại, đường truyền yếu có thể làm hình
trễ dần; bấm lại nút video để nối lại.

Ô `model` ở hàng kết nối: mặc định `KHY10S90` (camera 10x, chỉ ảnh thường), ẩn tab Thermal / Laser, bảng màu, PiP,
các kiểu chụp có ảnh nhiệt và tắt bấm-video-để-đo-nhiệt. `Có nhiệt / laser` hiện lại tất cả. CLI không lọc theo model.

Bảng `Gimbal` có bốn nút đẩy `Lên`/`Xuống`/`Trái`/`Phải` (`PTZ` 01..04): giữ để chạy, nhả là dừng. Chưa thử
trên máy thật nên chiều và tốc độ chưa xác nhận.

Nút `Xoay hình 180°` dưới video chỉ xoay hình đang xem trong app (khi hình bị ngược), không gửi gì lên gimbal; ảnh và
video trên thẻ nhớ không đổi. Nút `Rotate 0/180` trong tab Image mới là cài đặt trên gimbal (`ROT`).

Nút `Tự kết nối` (thanh trên, mặc định tắt): mở liên kết và video 1080p ngay khi mở app, rồi gửi một gói đọc (`PA2`)
mỗi 2 s để thanh trạng thái biết gimbal còn trả lời. Không gửi lệnh ghi hay chuyển động. Bấm `Ngắt` thì không tự nối
lại. App nhớ nút này và nút `Xoay hình 180°` giữa các lần mở.

Nút `Chạm để xoay` dưới video (mặc định tắt, không nhớ giữa các lần mở): chạm một điểm, app đọc góc (`GIC`) rồi gửi
lệnh góc để điểm đó về giữa. `STOP` hủy lần chạm. Góc nhìn ngang mặc định 61,5° ở 1x lấy từ trang
bán, chưa đo; ô `zoom` phải nhập đúng số đang hiện trên hình. Chiều, độ chính xác trên máy thật chưa kiểm.

Nút `Bám mục tiêu` (mặc định tắt, không nhớ giữa các lần mở): chạm vào vật, app bám vật đó trong video bằng OpenCV
rồi gửi tốc độ quay `GSM` 10 lần/s để giữ vật ở giữa hình. Cần OpenCV có module `tracking`
(`libopencv-dev libopencv-contrib-dev`); thiếu thì nút bị khóa, phần còn lại vẫn chạy.

Cách điều khiển (mã ở `apps/gui/track-*`):

1. Đọc góc gimbal (`GIC`) khoảng 10 lần/s. Mỗi khung bám được ghép với góc camera tại lúc chụp (lúc nhận trừ `độ trễ
   hình`), ra hướng của vật trong hệ thế giới. Nhờ vậy gimbal tự quay không bị tính thành vật chạy.
2. Lọc Kalman trên hướng đó, loại lần đo nhảy bất thường, ngoại suy về hiện tại và ước lượng vận tốc của vật.
3. Lệnh quay = một nửa vận tốc của vật (làm trơn 3 s) + PI theo sai số hướng nhìn, có vùng chết gần giữa, giới hạn gia
   tốc 60°/s² và độ giật 600°/s³. Nhìn gần thẳng đứng thì tốc độ yaw được giảm chấn.

Mô phỏng 1 trục so với luật cũ (chưa đo trên máy thật): zoom nhập đúng thì vật chạy 10°/s bám sát hơn (sai số trung
bình 1,6° so với 2,2°), vật đứng yên chậm hơn một chút. Zoom nhập nhỏ hơn thật từ 1,5 lần thì luật mới lắc, kém luật cũ
rõ rệt: kiểm ô `zoom` hoặc tắt `bù vận tốc vật`.

- Giữ đúng chỗ đã chạm cho tới khi chạm chỗ khác. Vật bị che hoặc ra khỏi hình: gimbal trôi theo đà tối đa khoảng 2 s
  (chậm dần) rồi đứng chờ, thấy lại thì **tự quay bám tiếp**. Video đứng quá 0,7 s thì đứng ngay. Trong hình có vật
  khác giống hệt thì chỉ tìm quanh chỗ cũ.
- Kết thúc khi: `STOP`, `Dừng bám`, tắt nút, ngắt kết nối, tắt hoặc đổi luồng video, hoặc có lệnh chuyển động khác.
- Chữ camera in đè lên hình (khoảng cách, zoom, giờ quay, thẻ nhớ) được xóa khỏi bản hình dùng để bám, vì chữ đứng yên
  làm khung dính lại và gimbal quay mãi. Gimbal quay quá 25° mà khung không nhúc nhích thì tự dừng, phải chạm lại.
- Không đọc được góc quá 1 s thì gimbal đứng chờ.
- Góc đọc về đổi ngược chiều lệnh quay quá 3° thì tự dừng: bù trễ dựa vào góc này, sai chiều sẽ thành hồi tiếp dương.
- Ô `zoom` phải nhập đúng số đang hiện trên hình (máy này không trả hệ số zoom); nhập nhỏ hơn thật thì gimbal sẽ lắc.
- `độ trễ hình` mặc định 300 ms là ước lượng, **chưa đo**. `nhìn đón` mặc định 0 (giữ vật ở giữa).
- Gimbal quay ngược phía vật: đánh dấu `đảo yaw` / `đảo pitch` ở Joystick.
- Các hằng số lọc, vùng chết, gia tốc là giá trị khởi đầu, chưa hiệu chỉnh trên máy thật. Roll coi là 0.

Luật điều khiển cũ đã thử trên KHY10S90 thật (2026-12-16, zoom 1x, tối đa 5 °/s) với vật đứng yên. Luật mới ở trên mới
chạy với gimbal giả và mô phỏng, **chưa thử trên máy thật**. Không dùng lệnh bám có sẵn vì KHY10S90 (`VSN` `33k` / `M03310`,
2026-12-16) nhận `LOC`/`TRC` nhưng không bám; thư viện vẫn giữ `trackPoint()` cho model khác.

Nút `Ghi stream`: lưu luồng video đang nhận (kèm chữ OSD camera đã vẽ sẵn) vào `topotek/*.mkv` trong thư mục Videos của
người dùng, không nén lại, không cần thẻ nhớ. Video bị ngắt thì file được đóng và phải bấm ghi lại.

Bảng `Camera`: ngày/đêm, ISO, độ phân giải ảnh và video; model đầy đủ có thêm cân bằng trắng, bù sáng EV, menu OSD (đo
trên KHY10S90: ba lệnh này bị bỏ qua). ISO và độ phân giải theo tài liệu hãng 2020, chưa thử; máy này không trả giá trị
ISO hiện tại nên app không đọc lại được.

Bố cục:

- Thanh trên: trạng thái điều khiển (theo gói đã nhận thật) và video, nút `Kết nối` (hàng kết nối tự ẩn khi đã
  mở), nút `Nâng cao` (các tab đầy đủ lệnh), nút `STOP` luôn hiện.
- Thanh trái: cài đặt ảnh, thẻ nhớ, chụp, `Quay`, `Dừng quay`.
- Thanh phải: gimbal, khung hình (PiP), zoom, focus, camera, bảng màu, nhiệt/LRF, joystick. Bảng bật ra nằm trên
  video; đóng bảng là nhả mọi nút đang giữ trong đó.

Joystick: kéo núm giữa (tốc độ theo độ lệch), giữ mũi tên (một trục, hết tốc độ), kéo vòng ngoài để chỉnh tốc
độ (1..99, mặc định 10). Nhả, đóng bảng, mất focus hoặc `STOP` đều gửi dừng. Kéo lên mặc định gửi pitch âm
(bản Python và ArduPilot coi pitch dương là xuống, PDF ghi ngược lại). Chiều quay và đơn vị tốc độ **chưa đo**:
nếu gimbal đi ngược, đánh dấu `đảo yaw` / `đảo pitch` (không được nhớ sau khi đóng app).

Dừng chuyển động:

- Nút giữ (rate, zoom, focus, aperture, dzoom) gửi dừng khi nhả, kéo chuột ra ngoài, mất focus,
  đổi tab, cửa sổ mất kích hoạt, ngắt kết nối, đóng app, `Ctrl+C`/`SIGTERM`/`SIGHUP`/`SIGQUIT`.
- `STOP`: dừng gimbal (hủy goto chờ và bench), tắt laser (kể cả đã `LRF enable`), và gửi dừng zoom, focus,
  khẩu độ, zoom số (camera từng được giữ) dù nút đã nhả.
- `LRF enable` được coi như laser đang phát: ngắt kết nối hoặc đóng app cũng tắt.
- Ngắt kết nối hoặc đóng app luôn gửi `stop`, kể cả khi gimbal đang đi theo lệnh `goto` không chờ.
- **Không gửi được gì** khi: `kill -9`, app treo hoặc crash, mất X server, mất điện, rút mạng, hoặc bấm
  `Ctrl+Z` ở terminal đang chạy GUI (GUI bị đóng băng; chỉ CLI bắt tín hiệu này).
  Gimbal có tự dừng rate khi mất lệnh hay không: chưa đo.

Hỏi xác nhận trước `calibrate`, `motor off` và laser liên tục. Các lệnh làm chuyển động hoặc phát
laser khác (kể cả `bench`, `raw`, `LRF single`, `LRF enable`) gửi ngay khi bấm.

Bấm lên video gửi `tpoint` với tọa độ pixel của khung hình đã giải mã (khi đã kết nối). Hệ tọa độ
của gimbal chưa đo; gói chỉ chứa x, y tới 999 nên phần lớn khung 1080p sẽ bị báo ngoài dải.

Không có chức năng nào bị khóa theo model. Nút mà tác giả bản Python không thấy tác dụng trên KHT30B
(focus, dzoom, đặt mag, rotate, gps, uav) có chú thích khi rê chuột. Cờ `--force` (bỏ giới hạn góc)
chỉ có ở CLI.

## topotek-cli

File chạy: `build/apps/cli/topotek-cli`. Tên lệnh và tham số theo `kht30b.py`; `--help` in đủ cú pháp.

```sh
topotek-cli --dry-run goto 10 20 --wait   # in gói sẽ gửi, không mở socket
topotek-cli selftest                      # không cần thiết bị

# Thử với gimbal giả (hai terminal)
fake-gimbal                               # nghe 127.0.0.1:9003
topotek-cli --ip 127.0.0.1 --local-port 0 --json info

# Gimbal thật: đọc lại mục "Lệnh làm chuyển động hoặc phát laser" trước khi chạy
topotek-cli attitude
topotek-cli --log packets.log goto -30 10 --wait
topotek-cli iso 400                # auto, 100, 200, 400, 800 hoặc 1600
```

| Cờ | Ý nghĩa |
|---|---|
| `--ip`, `--port` | địa chỉ gimbal; mặc định lấy `KHT_IP`, `KHT_PORT`, rồi `192.168.144.108:9003` |
| `--local-port` | cổng UDP phía máy tính, mặc định 9004 (0: tự chọn) |
| `--serial <dev>` | dùng UART thay UDP, xem mục serial ở trên |
| `--dry-run` | in gói (byte lạ dạng `\xNN`), không mở socket, không in kết quả; mã 0 chỉ nghĩa là tham số hợp lệ |
| `--json` | in JSON thay cho `k=v` |
| `-v`, `--log <file>` | gói thô ra stderr / ghi nối vào file kèm giờ UTC |
| `--force` | bỏ giới hạn góc phần mềm |

Mã thoát: 0 xong; 1 không gửi được, không có phản hồi, gimbal trả `ERE`, hoặc `goto --wait` không tới
đích; 2 tham số sai (không gửi gì); 128+N bị tín hiệu N ngắt. Lệnh ghi không có giá trị đọc lại
(`home`, `day`, `gps`...) thoát 0 ngay khi gói đã gửi: **đó không phải xác nhận gimbal đã làm**.
Lệnh ghi có ID đọc lại được thì in giá trị đọc lại để người dùng tự đối chiếu.

### Lệnh làm gimbal chuyển động hoặc phát laser

| Lệnh | Tác động |
|---|---|
| `goto`, `yaw`, `pitch`, `home`, `down90` | xoay gimbal; không có `--wait` thì CLI thoát ngay, gimbal vẫn đang đi |
| `rate` | xoay liên tục `sec` giây rồi dừng |
| `jog` | đẩy lên/xuống/trái/phải (`PTZ` 01..04) `sec` giây, mặc định 0.5, rồi dừng |
| `bench` | xoay qua nhiều đích, về home trước và sau |
| `calibrate --yes`, `motor on/off`, `ymode` | có thể làm gimbal chuyển động hoặc mất giữ |
| `raw` | gửi gì cũng được, kể cả lệnh chuyển động; CLI không tự dừng |
| `zoom`, `focus`, `aperture`, `dzoom`, `zfp`, `mag <x>` | chuyển động ống kính hoặc đổi zoom |
| `lrf single`, `lrf cont`, `lrf enable` | **laser**: coi như đang phát; `lrf stop` gửi lệnh tắt |
| `synctime`, `pip`, `palette`, `rec`, `res`, `bitrate`, `codec`, `fog`, `rotate`... | không chuyển động, nhưng đổi cấu hình hoặc ghi lên thiết bị |

`Ctrl+C`, `SIGTERM`, `SIGHUP`, `SIGQUIT`, `Ctrl+Z` (`SIGTSTP`, không tạm dừng được tiến trình): CLI gửi lệnh dừng (`PTZ` 00 và lệnh dừng của chuyển động
đang chạy) rồi mới thoát; lệnh còn kẹt trong một lần chờ dài bị kết thúc sau khoảng 3 s. `kill -9`,
mất điện hay mất mạng thì không gửi được gì.

`lrf stop` chỉ in `status=sent, not confirmed` (mã 0 khi gói đã gửi): gói LRF nhận về có thể là luồng lúc
rảnh hay echo nên **không xác nhận laser đã tắt**. `-v` và `--log` ghi trên luồng riêng: đầu đọc bị kẹt không
giữ chân lệnh gửi; CLI đợi log ghi xong rồi mới thoát, `Ctrl+C` vẫn kết thúc được.

### Khác với bản Python

- Lệnh dừng được gửi 3 lần.
- `lrf cont`, `lrf enable`: CLI gửi tắt laser khi thoát, sau thời gian `--wait` (mặc định 3 s).
- `aperture less|more` và `dzoom <cam> hold-up|hold-down` nhận thêm `[sec]` (mặc định 1) rồi tự dừng.
- `pip`, `palette` luôn gửi 2 ký tự hex (`palette 3` gửi `03`).
- Có đọc lại sau khi ghi, có kiểm lựa chọn của `snap`, `pip`, `palette`.
- `rec on`, `rec toggle` và `snap` đọc thẻ trước; nếu gimbal báo không có thẻ TF thì không gửi lệnh ghi/chụp.
  `rec off` luôn được gửi. Khi REC không có phản hồi file, CLI hỏi lại trạng thái quay.
- Gói `w` mang ID vừa được ghi trong cùng phiên (echo hoặc xác nhận của lệnh ghi) không được coi là giá trị
  đọc lại. Hỏi lại cùng một ID thì chờ hết cửa sổ lặp (50 ms) rồi mới gửi.
- Phản hồi giống hệt câu hỏi không được coi là trả lời. Máy đã thử trả `IMG` kiểu này, nên `info` để
  `palette` trống và `palette` báo không đọc lại được (mã 1). Chưa rõ máy đó có trả giá trị thật bằng cách khác không.
- Phản hồi từ module khác module được hỏi (ví dụ `VSN` của D khi hỏi M) bị bỏ.

## Dùng thư viện

```cpp
std::string error;
auto transport = topotek::UdpTransport::open({}, error);  // 192.168.144.108:9003, local 9004
if (!transport) { /* in error */ }
topotek::Gimbal gimbal(std::move(transport));
const auto angles = gimbal.attitude();   // std::optional
gimbal.goTo(10.0, 20.0);                 // ném std::invalid_argument khi tham số sai
```

`setPacketLogger` gọi logger trên một luồng riêng; `flushPacketLog(timeout)` đợi logger nhận hết. Hàng đợi
tối đa 10000 gói, phần bị bỏ được đếm ở `stats().logDropped`.

Ứng dụng phải tự bắt Ctrl+C: destructor (nơi dừng rate, zoom, focus...) không chạy khi tiến trình
bị tín hiệu giết.

## File giới hạn góc

Đọc bằng `topotek::loadLimits`, truyền vào `GimbalOptions::limits`. Khóa không ghi giữ mặc định.

```
yaw_min = -280
yaw_max = 280
pitch_min = -30
pitch_max = 120
```

## Chưa chốt, phải đo trên máy thật

- LRF: thư viện chỉ nhận số đo có dấu chấm (`00123.4`), bỏ qua echo `00`..`03`. Máy thật có echo hay
  không và định dạng số đo ra sao chưa đo.

- Đơn vị tốc độ (`rate`, `goto`): Python ghi 1 °/s, PDF ghi 0.1 °/s.
- Chiều pitch dương: Python xuống, PDF lên.
- `PTZ` 06/07 (lock/follow) và `ZMC` 01/02 (zoom ra/vào): các nguồn ghi ngược nhau, thư viện theo Python.
- Giới hạn góc: PDF hẹp hơn mặc định ở trên (yaw ±150, pitch ±90).
