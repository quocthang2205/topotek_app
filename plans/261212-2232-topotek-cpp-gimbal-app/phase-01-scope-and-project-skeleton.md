---
phase: 1
title: Scope and project skeleton
status: completed
priority: P1
effort: ''
dependencies: []
---

# Phase 1: Scope and project skeleton

## Overview

Repo riêng, khung CMake build sạch, đủ gói phụ thuộc.

## Requirements

- C++17, CMake >= 3.16. Máy này đã có g++ 13.3, CMake 3.28, `qtbase5-dev` 5.15.13, `libgstreamer1.0-dev` 1.24.2.
- Thư viện lõi không phụ thuộc Qt hay thư viện ngoài.

## Related Code Files

- Create: `CMakeLists.txt`, `README.md`, `.gitignore`, `NOTICE`
- Create: `libs/topotek/{include/topotek,src}/`, `apps/cli/`, `apps/gui/`, `tools/fake-gimbal/`, `tests/`

## Implementation Steps

1. Thư mục đang nằm trong git repo của `/home/thang`. Tạo repo riêng (máy laptop, không sudo): `git init` trong thư mục project. Kiểm: `git rev-parse --show-toplevel` phải ra chính thư mục đó.
2. Cân nhắc đổi `topotek app` thành `topotek-app` (tên có khoảng trắng dễ lỗi script). Đổi trước khi có build. (2026-12-13: đã đổi thành `topotek_app`.)
3. Cài gói còn thiếu (laptop, cần sudo): `libcli11-dev nlohmann-json3-dev libgstreamer-plugins-base1.0-dev gstreamer1.0-libav gstreamer1.0-plugins-good`. Kiểm bằng `dpkg -l <tên>`.
4. Tạo CMake với các target `topotek` (static), `topotek-cli`, `topotek-gui`, `fake-gimbal`, test chạy bằng CTest.
5. `NOTICE`: ghi nguồn `topotek-kht30b-control` và giấy phép MIT vì code C++ port theo nó.
6. Lưu 3 PDF protocol và commit tham chiếu vào `docs/reference/`.

## Success Criteria

- [ ] `cmake -B build && cmake --build build` sạch, `ctest` chạy được.
- [ ] Git top-level là thư mục project.

## Risk Assessment

- Model gimbal khác KHT30B: một số lệnh có thể không hỗ trợ. Xử lý ở phase 5 bằng hồ sơ khả năng theo model.
