#!/usr/bin/env python3
"""Hỏi gimbal bằng gói đọc. Hàm dựng gói chỉ tạo được bit 'r' nên không ghi và không chuyển động."""
import datetime
import socket
import sys
import time

DEVICE = ("192.168.144.108", 9003)
LOCAL_PORT = 9004
WAIT_S = 0.7

# Không có LRF: chưa rõ câu đọc của nó có làm phát laser hay không.
QUERIES = [
    ("G", "PA2"), ("G", "VSN"), ("G", "VER"), ("G", "GAA"), ("G", "GAC"), ("G", "GIC"), ("G", "GMS"),
    ("D", "VSN"), ("D", "VID"), ("D", "BIT"), ("D", "PIP"), ("D", "IMG"), ("D", "DZM"), ("D", "DFG"),
    ("D", "REC"), ("D", "SDC"), ("D", "AWB"), ("D", "EVS"), ("D", "ISO"), ("D", "PIC"), ("D", "TMP"),
    ("D", "ROT"), ("D", "MUL"), ("D", "TRC"),
    ("M", "VSN"), ("M", "ZOM"), ("M", "FOC"), ("M", "SWH"), ("M", "MUL"),
    ("E", "VSN"), ("E", "IMG"), ("E", "DZM"),
]


def read_frame(dst, ident):
    body = f"#TPP{dst}2r{ident}00".encode("ascii")
    return body + f"{sum(body) & 0xFF:02X}".encode("ascii")


def main(log_path):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind(("0.0.0.0", LOCAL_PORT))
    sock.settimeout(0.05)
    results = []
    with open(log_path, "x", encoding="utf-8") as log:  # 'x': không ghi đè log cũ
        def note(arrow, data):
            stamp = datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="milliseconds")
            log.write(f"{stamp} {arrow} {data.decode('latin-1').encode('unicode_escape').decode()}\n")

        for dst, ident in QUERIES:
            request = read_frame(dst, ident)
            replies = []
            for _attempt in range(2):
                sock.sendto(request, DEVICE)
                note("->", request)
                end = time.monotonic() + WAIT_S
                while time.monotonic() < end:
                    try:
                        data, peer = sock.recvfrom(2048)
                    except socket.timeout:
                        continue
                    if peer[0] != DEVICE[0]:
                        continue
                    note("<-", data)
                    if ident.encode() in data or b"ERE" in data:
                        replies.append(data)
                        end = min(end, time.monotonic() + 0.1)  # gom bản lặp rồi đi tiếp
                if replies:
                    break
            results.append((dst, ident, request, replies))
    sock.close()
    for dst, ident, request, replies in results:
        unique = list(dict.fromkeys(replies))
        if not unique:
            verdict = "khong tra loi"
        elif unique == [request]:
            verdict = "chi doi lai goi hoi"
        else:
            verdict = "  ".join(r.decode("latin-1", "replace") for r in unique)
        print(f"{dst} {ident}: {verdict}")


if __name__ == "__main__":
    main(sys.argv[1])
