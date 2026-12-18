# Graph Report - topotek_app  (2026-12-15)

## Corpus Check
- 176 files · ~72,066 words
- Verdict: corpus is large enough that graph structure adds value.
- Unclassified: 12 file(s) not represented in the graph (top: .log 8, (none) 2, .cmake 1)

## Summary
- 2305 nodes · 4806 edges · 126 communities (105 shown, 21 thin omitted)
- Extraction: 84% EXTRACTED · 16% INFERRED · 0% AMBIGUOUS · INFERRED: 770 edges (avg confidence: 0.85)
- Token cost: 0 input · 0 output

## Community Hubs (Navigation)
- Gimbal Core Library
- GUI Hold Buttons
- RTSP Setup and Stream
- Focus Overlay Actions
- KHT30B Packet Codec (Python)
- Main Window Layout
- Connection Bar and Auto-connect
- Logging and Bench Tests
- Transport UDP and Serial
- Goto and Attitude Motion
- File and Write Exchange
- CLI Argument Parsing
- Build and Packaging Targets
- Bench Motion Tests
- Aperture and Zoom Controls
- GPS Telemetry Types
- POSIX System Headers
- CLI Command Tests
- CLI Value Parsing
- Gimbal Controller Telemetry
- Packet Log Queue
- Output Formatting
- Camera Overlay UI
- Angle Modes and Motion
- Gimbal Motion Commands
- Connection and Camera Panel
- Controller Connection State
- Shutdown and Video Stop
- Fake Gimbal Responder
- Threading Primitives
- Codec Tests
- CLI Args Options
- Attitude and Lens Queries
- Interrupt Handling
- Test Rigs (CLI and Fake)
- Attitude and Image Commands
- GUI Input Test Widgets
- CLI Exit and Signal Tests
- Random and Thread Utilities
- GUI Entry and Memory
- Touch-to-move Tests
- Stream Framer Tests
- Gimbal Limits and Defaults
- Gimbal IO Loop
- Captured Reply Decode Tests
- Video Widget
- Gimbal Safety Stop Tests
- Camera Panel Tests
- Connection Dialog Tests
- Dry-run and Command Table Tests
- System Headers (Connection)
- Gimbal Controller Disconnect
- Button Glyph Types
- Pending Request Tracking
- Self-test Cases
- Packet Frame Building
- Touch-to-move Plan Notes
- Fake RTSP Camera
- GUI Rig Tests
- Top Bar Controls
- Handler Blocking Tests
- CLI Test Cases
- Frame Waiter Helpers
- Dry-run and Packet Log
- Gimbal Info Queries
- Phase Plan Notes
- CLI Process Rig
- Packet Build and Parse Tests
- License and Command Inventory
- Gimbal Motion Panel
- Signal Watcher
- Test Main Harness
- CLI Process Wrapper
- Hold Stop Tests
- Duplicate Packet Tests
- Stream Framer
- Thermal and LRF Types
- GUI Hold Tests
- Attitude Command Bench
- Packet IO and Fake Gimbal
- Signal Watcher Impl
- Video Stream Tests
- Serial Transport
- Bench Pitch Corrections
- SD Info Types
- Fake Gimbal Options
- Gimbal Design Notes
- Stick Input Tests
- CLI Command Registry
- Auto-connect Impl
- Serial CLI Tests
- Concurrency Tests
- Bench Summary Types
- Gimbal Sensors
- Build Targets and Scope
- Codec and Framing
- Fake Rig Helpers
- Telemetry Types
- Diagnostics Panel
- Lens Read Tests
- Jog Button Tests
- Datetime Probe Script
- JSON Output Tests
- Thermal Frame Types
- Raw Packet Log Types
- PTY Test Harness
- Dry-run Transport
- Every Command Tests
- Serial Receive
- Fake Gimbal Received
- Frame Listener
- LRF and Stderr Tests
- Dzoom and Jog Types
- Goto Result Types
- Query Types
- Full Pipe Test Helper
- Silent Server Test Helper
- Link Opener
- Fog Mode Enum
- Record Action Enum
- Config and GUI Notes
- Option Spec
- Gimbal Controller Panel
- KHT30B License
- Image System Commands
- Lens Commands

## God Nodes (most connected - your core abstractions)
1. `Gimbal` - 266 edges
2. `Context` - 63 edges
3. `PanelBase` - 49 edges
4. `GimbalController` - 47 edges
5. `VideoPipeline` - 40 edges
6. `Joystick` - 39 edges
7. `Millis` - 37 edges
8. `MainWindow` - 36 edges
9. `VideoWidget` - 31 edges
10. `PacketLogQueue` - 29 edges

## Surprising Connections (you probably didn't know these)
- `topotek static library target` --semantically_similar_to--> `topotek C++17 library (Gimbal, codec, transports)`  [INFERRED] [semantically similar]
  libs/topotek/CMakeLists.txt → README.md
- `topotek-cli target` --semantically_similar_to--> `topotek-cli (46 subcommands)`  [INFERRED] [semantically similar]
  apps/cli/CMakeLists.txt → README.md
- `topotek-gui target` --semantically_similar_to--> `topotek-gui (Qt GUI + GStreamer video)`  [INFERRED] [semantically similar]
  apps/gui/CMakeLists.txt → README.md
- `fake-gimbal executable` --semantically_similar_to--> `fake-gimbal (simulated gimbal on 127.0.0.1)`  [INFERRED] [semantically similar]
  tools/fake-gimbal/CMakeLists.txt → README.md
- `Open questions (pitch direction, manual movement)` --semantically_similar_to--> `Unverified items needing hardware measurement (units, pitch sign, PTZ 06/07, ZMC, LRF)`  [INFERRED] [semantically similar]
  docs/hardware-verification.md → README.md

## Import Cycles
- None detected.

## Hyperedges (group relationships)
- **Topotek SHD/SMT/T series protocol documents sharing one frame format** — docs_reference_shd, docs_reference_smt, docs_reference_t [INFERRED 0.95]
- **KHT30B packet encode/decode layer (CRC, build, parse)** — docs_reference_kht30b_7b5a3f1_py_crc, docs_reference_kht30b_7b5a3f1_py_build, docs_reference_kht30b_7b5a3f1_py_parse [EXTRACTED 1.00]
- **Closed-loop gimbal positioning (goto, attitude, goto_wait)** — docs_reference_kht30b_7b5a3f1_py_kht30b_goto, docs_reference_kht30b_7b5a3f1_py_kht30b_attitude, docs_reference_kht30b_7b5a3f1_py_kht30b_goto_wait [EXTRACTED 1.00]
- **Topotek C++ app phases 1-7 sequential chain** — plans_261212_2232_topotek_cpp_gimbal_app_phase_01_scope_and_project_skeleton, plans_261212_2232_topotek_cpp_gimbal_app_phase_02_protocol_core, plans_261212_2232_topotek_cpp_gimbal_app_phase_03_transport_device_layer_and_fake_gimbal, plans_261212_2232_topotek_cpp_gimbal_app_phase_04_cli_parity, plans_261212_2232_topotek_cpp_gimbal_app_phase_05_hardware_verification, plans_261212_2232_topotek_cpp_gimbal_app_phase_06_qt_gui_and_rtsp_video, plans_261212_2232_topotek_cpp_gimbal_app_phase_07_uart_and_packaging [EXTRACTED 1.00]
- **Protocol sources compared: PY library, ArduPilot driver, Topotek PDFs** — plans_261212_2232_topotek_cpp_gimbal_app_research_command_inventory_python_library, plans_261212_2232_topotek_cpp_gimbal_app_research_command_inventory_ardupilot_mount, plans_261212_2232_topotek_cpp_gimbal_app_research_command_inventory_topotek_pdf_protocol, plans_261212_2232_topotek_cpp_gimbal_app_research_command_inventory_source_discrepancies [EXTRACTED 1.00]
- **Three touch-to-move approaches** — plans_261213_2135_touch_to_move_plan_hold_to_move, plans_261213_2135_touch_to_move_plan_tap_once, plans_261213_2135_touch_to_move_plan_gimbal_tracking [EXTRACTED 1.00]
- **CMake build graph: library, CLI, GUI, fake-gimbal and tests** — libs_topotek_cmakelists_topotek_lib, apps_cli_cmakelists_topotek_cli, apps_gui_cmakelists_topotek_gui_lib, tools_fake_gimbal_cmakelists_fake_gimbal_lib, tests_cmakelists_test_support [EXTRACTED 1.00]
- **Hardware-free test suites (core, CLI, GUI) built on test-support and fake-gimbal** — tests_cmakelists_core_tests, tests_cmakelists_cli_tests, tests_cmakelists_gui_tests, tests_cmakelists_test_support, tools_fake_gimbal_cmakelists_fake_gimbal_lib [EXTRACTED 1.00]
- **Hardware findings feeding unverified/open README items** — docs_hardware_verification_open_questions, docs_hardware_verification_camera_command_test, docs_hardware_verification_image_flipped, readme_unverified_open_items [INFERRED 0.75]

## Communities (126 total, 21 thin omitted)

### Community 0 - "Gimbal Core Library"
Cohesion: 0.02
Nodes (31): Gimbal, aborted_, apertureActive_, askedKeys_, closing_, dataMutex_, dzoomHeld_, dzoomUsed_ (+23 more)

### Community 1 - "GUI Hold Buttons"
Cohesion: 0.05
Nodes (22): HoldButton::releaseHold(), HoldButton::startHold(), HoldButton, held_, HoldButton::HoldButton(), public, isHoldKey(), Joystick::flush() (+14 more)

### Community 2 - "RTSP Setup and Stream"
Cohesion: 0.05
Nodes (27): beforeSend(), correctedSetupUrl(), freeLocation(), installRtspSetupFix(), VideoPipeline::checkBus(), VideoPipeline::deliver(), VideoPipeline::launch(), VideoPipeline::stop() (+19 more)

### Community 3 - "Focus Overlay Actions"
Cohesion: 0.12
Nodes (21): makeFocusOverlay(), addBench(), addQueries(), addModes(), addRate(), addDisplay(), addEncoder(), addApertureMag() (+13 more)

### Community 4 - "KHT30B Packet Codec (Python)"
Cohesion: 0.06
Nodes (55): ang4(), build(), _check_mode(), crc(), decode_att(), decode_tmp(), KHT30B class, KHT30B.ask (+47 more)

### Community 5 - "Main Window Layout"
Cohesion: 0.06
Nodes (16): MainWindow::buildVideoArea(), MainWindow, advanced_, autoConnect_, drawer_, ip_, MainWindow::MainWindow(), public (+8 more)

### Community 6 - "Connection Bar and Auto-connect"
Cohesion: 0.09
Nodes (23): barButton(), forwardTo(), makeBarFrame(), tabButton(), addJogButtons(), choice(), gimbalOverlay(), makeControlBar() (+15 more)

### Community 7 - "Logging and Bench Tests"
Cohesion: 0.05
Nodes (19): MockState, arrived, failSend, inbox, respond, sent, MockTransport, state_ (+11 more)

### Community 8 - "Transport UDP and Serial"
Cohesion: 0.05
Nodes (15): Link, serialDevice, udp, UdpConfig, deviceIp, devicePort, localPort, UdpTransport (+7 more)

### Community 9 - "Goto and Attitude Motion"
Cohesion: 0.07
Nodes (28): BenchOptions, count, homeDelay, settleDelay, wait, GotoWaitOptions, attitudeTimeout, expectedEpoch (+20 more)

### Community 10 - "File and Write Exchange"
Cohesion: 0.11
Nodes (31): FileFeedback, fileId, success, SnapKind, Thermal, Visible, VisibleAndThermal, WithTemperature (+23 more)

### Community 12 - "Build and Packaging Targets"
Cohesion: 0.08
Nodes (34): topotek-cli target, topotek-gui target, topotek-gui-lib static library, cmake/packaging.cmake, Root CMake project topotek_gimbal, TOPOTEK_SANITIZE option, Camera command effect test (AWB, EVS, MNU, IRC), Echo-only replies (IMG, AWB, EVS, ISO, PIC, MUL) (+26 more)

### Community 13 - "Bench Motion Tests"
Cohesion: 0.07
Nodes (11): Millis, Gimbal::flushPacketLog(), Gimbal::watch(), Gimbal::abortWaits(), Gimbal::exchange(), Gimbal::onIoThread(), Gimbal::request(), TEST_CASE() (+3 more)

### Community 14 - "Aperture and Zoom Controls"
Cohesion: 0.08
Nodes (30): ApertureAction, Less, More, Stop, FocusAction, Auto, Far, Manual (+22 more)

### Community 15 - "GPS Telemetry Types"
Cohesion: 0.11
Nodes (26): GpsFix, altM, headingDeg, latDeg, lonDeg, UavState, pitchDeg, rollDeg (+18 more)

### Community 16 - "POSIX System Headers"
Cohesion: 0.13
Nodes (4): Clock, UdpTransport::Peer, address, Clock

### Community 17 - "CLI Command Tests"
Cohesion: 0.06
Nodes (3): TEST_CASE(), TEST_CASE(), TEST_CASE()

### Community 18 - "CLI Value Parsing"
Cohesion: 0.16
Nodes (21): parseChoice(), parseInteger(), codec(), day(), fog(), night(), palette(), pip() (+13 more)

### Community 19 - "Gimbal Controller Telemetry"
Cohesion: 0.07
Nodes (17): GimbalController::stats(), Transport, Stats, duplicates, errorReplies, logDropped, received, rejected (+9 more)

### Community 20 - "Packet Log Queue"
Cohesion: 0.08
Nodes (14): PacketLogQueue::dropped(), PacketLogQueue::run(), PacketLogQueue, changed_, delivered_, generation_, logger_, mutex_ (+6 more)

### Community 21 - "Output Formatting"
Cohesion: 0.12
Nodes (13): point(), formatNumber(), hexBytes(), jsonQuote(), printablePacket(), Value, data_, items_ (+5 more)

### Community 22 - "Camera Overlay UI"
Cohesion: 0.11
Nodes (12): makeCameraOverlay(), sendFrame(), setting(), markFullModelOnly(), feedbackText(), makeCapturePanel(), megabytes(), makeImagePanel() (+4 more)

### Community 23 - "Angle Modes and Motion"
Cohesion: 0.09
Nodes (22): AngleMode, Encoder, Gyro, JogDir, Down, Left, Right, Up (+14 more)

### Community 24 - "Gimbal Motion Commands"
Cohesion: 0.17
Nodes (20): calibrate(), down90(), home(), jog(), moveOptions(), pitch(), rate(), singleAxis() (+12 more)

### Community 25 - "Connection and Camera Panel"
Cohesion: 0.10
Nodes (5): makeConnectionBar(), namedButton(), portBox(), makeThermalLaserPanel(), makeTouchMove()

### Community 26 - "Controller Connection State"
Cohesion: 0.08
Nodes (7): GimbalController, gimbal_, jobs_, nextJob_, public, running_, timer_

### Community 27 - "Shutdown and Video Stop"
Cohesion: 0.10
Nodes (9): MainWindow::shutdown(), VideoWidget, clickToMove_, flipped_, frame_, picking_, public, stopped_ (+1 more)

### Community 28 - "Fake Gimbal Responder"
Cohesion: 0.17
Nodes (11): FakeGimbal::run(), answer(), hex8(), Model, encoderStream_, fileCounter_, gyroStream_, options_ (+3 more)

### Community 29 - "Threading Primitives"
Cohesion: 0.17
Nodes (3): printable(), show(), secondsSince()

### Community 30 - "Codec Tests"
Cohesion: 0.13
Nodes (9): attitudeFromFrame(), decodeAttitude(), decodeS16(), decodeThermal(), isLrfMeasurement(), parseDecimal(), Gimbal::updateTelemetry(), collectLrf() (+1 more)

### Community 31 - "CLI Args Options"
Cohesion: 0.18
Nodes (16): Args, command, options, positional, bad(), CommandOptions, find(), looksLikeOption() (+8 more)

### Community 32 - "Attitude and Lens Queries"
Cohesion: 0.26
Nodes (16): angles(), attitude(), bitrate(), focusPosition(), readDigitalZoom(), zoomPosition(), goTo(), lrf() (+8 more)

### Community 33 - "Interrupt Handling"
Cohesion: 0.12
Nodes (10): Interrupt::Interrupt(), handledSignals(), Interrupt, changed_, finished_, mutex_, signal_, stops_ (+2 more)

### Community 34 - "Test Rigs (CLI and Fake)"
Cohesion: 0.11
Nodes (8): FakeGimbal::FakeGimbal(), FakeGimbal::stop(), FakeGimbal, fd_, mutex_, options_, stopping_, thread_

### Community 35 - "Attitude and Image Commands"
Cohesion: 0.10
Nodes (13): attitudeCommands(), imageCommands(), lensCommands(), motionCommands(), sensorCommands(), systemCommands(), Command, maxArgs (+5 more)

### Community 36 - "GUI Input Test Widgets"
Cohesion: 0.10
Nodes (5): Press, button, packet, tab, TEST_CASE()

### Community 37 - "CLI Exit and Signal Tests"
Cohesion: 0.11
Nodes (8): seconds, checkInterrupt(), Motion, args, startId, stopData, stopId, TEST_CASE()

### Community 38 - "Random and Thread Utilities"
Cohesion: 0.15
Nodes (7): SerialFake, mutex_, noisy_, pty_, random_, stopping_, thread_

### Community 39 - "GUI Entry and Memory"
Cohesion: 0.15
Nodes (7): main(), remember(), apply(), drawGlyph(), icon(), QApplication, app()

### Community 40 - "Touch-to-move Tests"
Cohesion: 0.14
Nodes (9): button(), expected(), moveSince(), prepare(), tap(), Target, pitch, yaw (+1 more)

### Community 41 - "Stream Framer Tests"
Cohesion: 0.17
Nodes (5): drainIdle(), pushAll(), samples(), TEST_CASE(), valid()

### Community 42 - "Gimbal Limits and Defaults"
Cohesion: 0.15
Nodes (10): Limits, pitchMax, pitchMin, yawMax, yawMin, loadLimits(), parseAngle(), trim() (+2 more)

### Community 43 - "Gimbal IO Loop"
Cohesion: 0.13
Nodes (13): GimbalOptions, duplicateWindow, limits, source, Gimbal::Gimbal(), Gimbal::sendContinuous(), Gimbal::sendMotion(), Gimbal::sendRepeated() (+5 more)

### Community 44 - "Captured Reply Decode Tests"
Cohesion: 0.12
Nodes (9): capture(), checkAttitude(), entry(), Exchange, reply, request, near(), replay() (+1 more)

### Community 45 - "Video Widget"
Cohesion: 0.17
Nodes (3): VideoWidget::stopVideo(), fittedRect(), VideoWidget::VideoWidget()

### Community 46 - "Gimbal Safety Stop Tests"
Cohesion: 0.14
Nodes (5): configure(), SerialTransport::open(), gimbalOn(), openOrThrow(), TEST_CASE()

### Community 47 - "Camera Panel Tests"
Cohesion: 0.13
Nodes (3): inOverlay(), quick(), TEST_CASE()

### Community 48 - "Connection Dialog Tests"
Cohesion: 0.12
Nodes (7): answerDialog(), Guarded, button, packet, tab, messages(), TEST_CASE()

### Community 49 - "Dry-run and Command Table Tests"
Cohesion: 0.17
Nodes (5): BoundPort, checkPackets(), lines(), primePeer(), TEST_CASE()

### Community 50 - "System Headers (Connection)"
Cohesion: 0.15
Nodes (3): Target, pitch, yaw

### Community 51 - "Gimbal Controller Disconnect"
Cohesion: 0.18
Nodes (4): GimbalController::disconnectDevice(), GimbalController::stopAll(), GimbalController::GimbalController(), packetLine()

### Community 52 - "Button Glyph Types"
Cohesion: 0.13
Nodes (15): Glyph, Camera, Focus, Gimbal, Link, Pad, Palette, RecordOff (+7 more)

### Community 53 - "Pending Request Tracking"
Cohesion: 0.13
Nodes (12): Pending, epoch, from, pitchStep, yawStep, Attitude, pitch, roll (+4 more)

### Community 54 - "Self-test Cases"
Cohesion: 0.18
Nodes (10): SelfTestCase, name, passed, encodeAngle(), encodeS8(), Gimbal::rate(), attitudeIs(), near() (+2 more)

### Community 55 - "Packet Frame Building"
Cohesion: 0.27
Nodes (7): toHex(), buildFrame(), checksum(), frameSize(), lengthFieldSize(), parseFrame(), StreamFramer::next()

### Community 56 - "Touch-to-move Plan Notes"
Cohesion: 0.14
Nodes (12): Measure the source discrepancies (speed unit, axis direction, PTZ 06/07, GSM vs YPR), Map video click to tpoint coordinates by real resolution, VideoWidget (GStreamer appsink -> QImage, auto-reconnect), Out of scope: tracking (LOC, TRC), AWB, ISO, EVS, MNU, per-axis speed, Plan: Touch to move (KHY10S90), Approach 3: gimbal built-in tracking (SYC/SPC/SUM), Approach 1: hold-to-move (rate proportional to offset from center), Phase 1: measure axis direction on real gimbal (awaiting user permission) (+4 more)

### Community 57 - "Fake RTSP Camera"
Cohesion: 0.18
Nodes (5): FakeRtspCamera, listener_, mutex_, stopping_, thread_

### Community 58 - "GUI Rig Tests"
Cohesion: 0.18
Nodes (4): GuiRig, fake, window, pumpUntil()

### Community 59 - "Top Bar Controls"
Cohesion: 0.23
Nodes (7): dotted(), linkText(), LinkWatch, received, sinceReply, makeTopBar(), toggle()

### Community 60 - "Handler Blocking Tests"
Cohesion: 0.16
Nodes (3): sentOnDestroy(), TEST_CASE(), thrice()

### Community 61 - "CLI Test Cases"
Cohesion: 0.26
Nodes (10): CliCase, args, dry, real, cliCases(), join(), Packets, r() (+2 more)

### Community 62 - "Frame Waiter Helpers"
Cohesion: 0.14
Nodes (10): Waiter, frames, Frame, data, dst, id, rw, src (+2 more)

### Community 63 - "Dry-run and Packet Log"
Cohesion: 0.18
Nodes (6): runOnDevice(), PacketLog, dryRun_, file_, verbose_, timestamp()

### Community 64 - "Gimbal Info Queries"
Cohesion: 0.21
Nodes (8): Gimbal::info(), Gimbal::raw(), Gimbal::read(), isPrintable(), Query, dst, id, key

### Community 65 - "Phase Plan Notes"
Cohesion: 0.23
Nodes (10): Phase 1: Scope and project skeleton, Phase 2: Protocol core, Phase 3: Transport, device layer and fake gimbal, Phase 4: CLI parity, Phase 5: Hardware verification, Phase 6: Qt GUI and RTSP video, Phase 7: UART and packaging, Plan: Topotek C++ gimbal app (+2 more)

### Community 66 - "CLI Process Rig"
Cohesion: 0.26
Nodes (6): CliResult, code, err, out, CliRig, fake

### Community 68 - "License and Command Inventory"
Cohesion: 0.21
Nodes (12): NOTICE file: MIT attribution to topotek-kht30b-control, Python selftest vectors ported as C++ tests, Topotek command inventory, ArduPilot AP_Mount_Topotek driver (AP, commit c43c50ac75), Gimbal commands (dst G: attitude, goto, rate, ymode, motor, calibrate), Laser rangefinder LRF command (dst E), Discrepancy: LRF dst address E (PY) vs M (AP); wrong address cannot stop laser, Discrepancy: pitch positive direction (PY down, PDF up) (+4 more)

### Community 69 - "Gimbal Motion Panel"
Cohesion: 0.31
Nodes (5): addAngles(), addGoto(), angles(), attitudeText(), makeGimbalPanel()

### Community 70 - "Signal Watcher"
Cohesion: 0.20
Nodes (4): SignalWatcher::install(), MainWindow, SignalWatcher, public

### Community 71 - "Test Main Harness"
Cohesion: 0.22
Nodes (6): fail(), main(), registry(), Case, name, Registrar

### Community 72 - "CLI Process Wrapper"
Cohesion: 0.22
Nodes (4): CliProcess, err_, out_, pid_

### Community 74 - "Duplicate Packet Tests"
Cohesion: 0.18
Nodes (3): gac(), TEST_CASE(), yawOf()

### Community 75 - "Stream Framer"
Cohesion: 0.18
Nodes (6): StreamFramer, buffer_, kMaxBuffered, kMaxFrame, StreamFramer::push(), StreamFramer::skipPartial()

### Community 76 - "Thermal and LRF Types"
Cohesion: 0.18
Nodes (10): DzoomInfo, raw, thermalX, visibleX, LrfResult, distanceM, lat, lon (+2 more)

### Community 77 - "GUI Hold Tests"
Cohesion: 0.31
Nodes (8): Expected, start, stop, expectedFor(), forEveryButton(), holdButtons(), holdThenLose(), Release

### Community 78 - "Attitude Command Bench"
Cohesion: 0.31
Nodes (4): bench(), rounded(), roundedOrNull(), watch()

### Community 79 - "Packet IO and Fake Gimbal"
Cohesion: 0.24
Nodes (3): main(), parseArguments(), parseNumber()

### Community 80 - "Signal Watcher Impl"
Cohesion: 0.20
Nodes (3): SignalWatcher::readSignal(), installShutdownOnSignals(), SignalWatcher::SignalWatcher()

### Community 81 - "Video Stream Tests"
Cohesion: 0.20
Nodes (3): failed(), hasFrame(), TEST_CASE()

### Community 82 - "Serial Transport"
Cohesion: 0.20
Nodes (4): SerialTransport, fd_, framer_, lastByteAt_

### Community 83 - "Bench Pitch Corrections"
Cohesion: 0.20
Nodes (8): BenchRow, corrections, pitchError, reached, targetPitch, targetYaw, yawError, summarizeAxis()

### Community 84 - "SD Info Types"
Cohesion: 0.22
Nodes (7): InfoResult, entries, sd, SdInfo, freeMb, totalMb, Gimbal::sdInfo()

### Community 85 - "Fake Gimbal Options"
Cohesion: 0.20
Nodes (9): mute(), Options, corruptCrc, delay, dropEvery, duplicate, model, port (+1 more)

### Community 86 - "Gimbal Design Notes"
Cohesion: 0.22
Nodes (7): fake-gimbal UDP responder (drop, duplicate, delay options), Gimbal class (single IO thread, request/expect, telemetry cache), gotoWait (poll angle 0.2s, compensate error, max 3 retries, 20s timeout), gimbal-controller (library callbacks -> Qt signals), Test attitudeSurvivesDroppedRequests (test_udp, flaky under CPU limit), lastPacket_.clear() in gimbal_request.cpp disables duplicate filter, Bug: stale duplicate reply accepted as answer to new request

### Community 88 - "CLI Command Registry"
Cohesion: 0.50
Nodes (6): allCommands(), commandOptions(), findCommand(), main(), printHelp(), run()

### Community 89 - "Auto-connect Impl"
Cohesion: 0.22
Nodes (4): installAutoConnect(), State, ticks, waiting

### Community 92 - "Bench Summary Types"
Cohesion: 0.22
Nodes (9): BenchSummary, aborted, averageSeconds, pitchMax, pitchMean, reached, rows, yawMax (+1 more)

### Community 93 - "Gimbal Sensors"
Cohesion: 0.31
Nodes (4): Gimbal::temperatureRange(), Gimbal::temperatureRegion(), Gimbal::temperatures(), padded()

### Community 94 - "Build Targets and Scope"
Cohesion: 0.22
Nodes (6): CMake targets (topotek static, topotek-cli, topotek-gui, fake-gimbal, CTest), topotek-cli (45 subcommands, --json, --dry-run, --log), CPack packaging (.deb / tar.gz), Tester report: topotek test run 2026-12-13, Concern: bench exits 0 even when no target reached (false Pass risk), Package check: tar.gz and .deb built, .deb not installed on clean machine

### Community 95 - "Codec and Framing"
Cohesion: 0.25
Nodes (8): Codec (encodeAngle, encodeS8, decodeAttitude, decodeThermal, encodeGps, encodeUav), Frame struct, buildFrame, parseFrame, Transport interface (send/receive) and UdpTransport, SerialTransport (termios, 115200 8N1, src U), Stream framer (reassemble by len field, resync on garbage), Layered architecture (CLI/GUI -> Gimbal -> Packet/Codec -> Transport), CRC = 8-bit sum of bytes, 2 uppercase hex chars, Topotek packet frame format (header, src, dst, len, rw, id, data, CRC)

### Community 96 - "Fake Rig Helpers"
Cohesion: 0.25
Nodes (3): FakeRig, fake, gimbal

### Community 97 - "Telemetry Types"
Cohesion: 0.25
Nodes (7): GimbalController::telemetry(), Telemetry, distanceM, encoder, gyro, thermal, Gimbal::telemetry()

### Community 98 - "Diagnostics Panel"
Cohesion: 0.29
Nodes (3): addLog(), makeDiagnosticsPanel(), optionalText()

### Community 103 - "Thermal Frame Types"
Cohesion: 0.25
Nodes (8): Thermal, centerC, maxC, maxX, maxY, minC, minX, minY

### Community 104 - "Raw Packet Log Types"
Cohesion: 0.25
Nodes (7): RawPacket, at, bytes, outgoing, Stamped, at, value

### Community 105 - "PTY Test Harness"
Cohesion: 0.29
Nodes (4): Pty, holder, master, path

### Community 108 - "Serial Receive"
Cohesion: 0.29
Nodes (3): millisUntil(), SerialTransport::receive(), SerialTransport::send()

### Community 109 - "Fake Gimbal Received"
Cohesion: 0.29
Nodes (4): FakeGimbal::received(), Outgoing, bytes, due

### Community 112 - "Dzoom and Jog Types"
Cohesion: 0.33
Nodes (6): DzoomStep, Down, HoldDown, HoldUp, Stop, Up

### Community 113 - "Goto Result Types"
Cohesion: 0.33
Nodes (6): GotoResult, attitude, cancelled, corrections, reached, sendFailed

### Community 114 - "Query Types"
Cohesion: 0.40
Nodes (5): Query, dst, id, key, position

### Community 116 - "Silent Server Test Helper"
Cohesion: 0.40
Nodes (3): SilentServer, fd, port

### Community 118 - "Fog Mode Enum"
Cohesion: 0.50
Nodes (4): FogMode, Auto, Manual, Off

### Community 119 - "Record Action Enum"
Cohesion: 0.50
Nodes (4): RecordAction, Start, Stop, Toggle

### Community 121 - "Option Spec"
Cohesion: 0.67
Nodes (3): OptionSpec, name, takesValue

## Knowledge Gaps
- **400 isolated node(s):** `name`, `takesValue`, `command`, `positional`, `options` (+395 more)
  These have ≤1 connection - possible missing edges or undocumented components. (Counts symbols only; 1055 node(s) total have ≤1 connection when file, concept and rationale nodes are included.)
- **21 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `Gimbal` connect `Gimbal Core Library` to `Focus Overlay Actions`, `Connection Bar and Auto-connect`, `Goto and Attitude Motion`, `File and Write Exchange`, `CLI Argument Parsing`, `Bench Motion Tests`, `Aperture and Zoom Controls`, `GPS Telemetry Types`, `CLI Value Parsing`, `Gimbal Controller Telemetry`, `Angle Modes and Motion`, `Gimbal Motion Commands`, `Threading Primitives`, `Codec Tests`, `Attitude and Lens Queries`, `Interrupt Handling`, `Gimbal IO Loop`, `Gimbal Controller Disconnect`, `Self-test Cases`, `Frame Waiter Helpers`, `Gimbal Info Queries`, `Gimbal Motion Panel`, `Attitude Command Bench`, `SD Info Types`, `Auto-connect Impl`, `Gimbal Sensors`, `Telemetry Types`, `Frame Listener`?**
  _High betweenness centrality (0.264) - this node is a cross-community bridge._
- **Are the 55 inferred relationships involving `Gimbal` (e.g. with `attitude()` and `bench()`) actually correct?**
  _`Gimbal` has 55 INFERRED edges - model-reasoned connections that need verification._
- **What connects `name`, `takesValue`, `command` to the rest of the system?**
  _400 weakly-connected nodes found - possible documentation gaps or missing edges._
- **Should `Gimbal Core Library` be split into smaller, more focused modules?**
  _Cohesion score 0.020202020202020204 - nodes in this community are weakly interconnected._
- **Why does `mutex` connect `CLI Argument Parsing` to `Gimbal Core Library`, `Interrupt Handling`, `RTSP Setup and Stream`, `Test Rigs (CLI and Fake)`, `Random and Thread Utilities`, `Logging and Bench Tests`, `POSIX System Headers`, `Packet Log Queue`, `Fake RTSP Camera`?**
  _High betweenness centrality (0.094) - this node is a cross-community bridge._
- **Are the 5 inferred relationships involving `GimbalController` (e.g. with `MainWindow::shutdown()` and `addLog()`) actually correct?**
  _`GimbalController` has 5 INFERRED edges - model-reasoned connections that need verification._
- **Should `GUI Hold Buttons` be split into smaller, more focused modules?**
  _Cohesion score 0.05160628844839371 - nodes in this community are weakly interconnected._