// Byte gửi ra: zoom, focus, aperture, zoompos, focuspos, zfp, mag, dzoom, pip, palette,
// day, night, ISO, rec, snap, rotate, res, codec, bitrate, fog, sd.
#include "responders.h"
#include "test_support.h"
#include "wait_until.h"

using namespace topotek;
using test::Rig;

TEST_CASE(zoomFocusApertureStartAndStop) {
    Rig rig;
    rig->zoom(ZoomDir::In);
    rig->zoom(ZoomDir::Out);
    rig->zoom(ZoomDir::Stop);
    CHECK_SENT(rig, "#TPPM2wZMC02", "#TPPM2wZMC01", "#TPPM2wZMC00", "#TPPM2wZMC00", "#TPPM2wZMC00");
    rig->focus(FocusAction::Near);
    rig->focus(FocusAction::Far);
    rig->focus(FocusAction::Auto);
    rig->focus(FocusAction::Manual);
    rig->focus(FocusAction::Stop);
    CHECK_SENT(rig, "#TPPM2wFCC01", "#TPPM2wFCC02", "#TPPM2wFCC10", "#TPPM2wFCC11", "#TPPM2wFCC00",
               "#TPPM2wFCC00", "#TPPM2wFCC00");
    rig->aperture(ApertureAction::Less);
    rig->aperture(ApertureAction::More);
    rig->aperture(ApertureAction::Stop);
    CHECK_SENT(rig, "#TPPM2wAPC01", "#TPPM2wAPC02", "#TPPM2wAPC00", "#TPPM2wAPC00", "#TPPM2wAPC00");
}

TEST_CASE(lensReads) {
    Rig rig;
    test::answerReads(rig, {{"ZOM", "FF0F"}, {"FOC", "0032"}, {"ZMP", "142"}});
    CHECK_EQ(rig->zoomPosition().value_or(0), -241);
    CHECK_EQ(rig->focusPosition().value_or(0), 50);
    CHECK_EQ(rig->magnification().value_or(0), 14.2);
    CHECK_SENT(rig, "#TPPM2rZOM00", "#TPPM2rFOC00", "#TPPM2rZMP00");
}

TEST_CASE(zoomFocusAndMagnificationWrites) {
    Rig rig;
    rig->setZoomFocus(-76, 50);
    rig->setZoomFocus(-76, std::nullopt);
    rig->setMagnification(12.3);
    CHECK_SENT(rig, "#tpPM8wZFPFFB40032", "#tpPM8wZFPFFB4NNNN", "#tpPM4wMUL0123");
    CHECK_THROWS(rig->setZoomFocus(40000, 0));
    CHECK_THROWS(rig->setMagnification(-1));
    CHECK_THROWS(rig->setMagnification(1000));
    CHECK_SENT(rig, );
}

TEST_CASE(digitalZoom) {
    Rig rig;
    rig->digitalZoom(0, 2.0);
    CHECK_SENT(rig, "#tpPD6wDZM00F020");
    for (const auto step : {DzoomStep::Up, DzoomStep::Down, DzoomStep::HoldUp, DzoomStep::HoldDown}) {
        rig->digitalZoomStep(1, step);
    }
    CHECK_SENT(rig, "#tpPD3wDZM10A", "#tpPD3wDZM10B", "#tpPD3wDZM10C", "#tpPD3wDZM10D");
    rig->digitalZoomStep(1, DzoomStep::Stop);
    CHECK_SENT(rig, "#tpPD3wDZM10E", "#tpPD3wDZM10E", "#tpPD3wDZM10E");
    CHECK_THROWS(rig->digitalZoom(10, 1));
    CHECK_THROWS(rig->digitalZoom(0, 100));
    test::answerReads(rig, {{"DZM", "0A14"}});
    const auto info = rig->readDigitalZoom();
    CHECK(info && info->thermalX == 1.0 && info->visibleX == 2.0 && info->raw == "0A14");
    CHECK_SENT(rig, "#TPPD2rDZM00");
}

TEST_CASE(displayCommands) {
    Rig rig;
    rig->pip();
    rig->pip(2);
    rig->palette();
    rig->palette(11);
    rig->day();
    rig->night();
    rig->rotate(0);
    rig->rotate(180);
    CHECK_SENT(rig, "#TPPD2wPIP0A", "#TPPD2wPIP02", "#TPPD2wIMG0A", "#TPPD2wIMG0B", "#TPPD2wIRC00",
               "#TPPD2wIRC01", "#TPPD2wROT00", "#TPPD2wROT02");
    CHECK_THROWS(rig->pip(4));
    CHECK_THROWS(rig->palette(12));
    CHECK_THROWS(rig->rotate(90));
    CHECK_SENT(rig, );
}

TEST_CASE(encoderCommands) {
    Rig rig;
    rig->resolution(2, 1);
    rig->codec(0, true);
    rig->codec(1, false);
    rig->bitrateKbps(2000);
    rig->bitrateMbps(3);
    rig->fog(FogMode::Manual, 10);
    CHECK_SENT(rig, "#TPPD2wVID21", "#TPPD2wENT01", "#TPPD2wENT10", "#tpPD6wBITK02000",
               "#tpPD6wBIT030000", "#tpPD3wDFG20A");
    CHECK_THROWS(rig->resolution(3, 0));
    CHECK_THROWS(rig->resolution(0, 4));
    CHECK_THROWS(rig->bitrateKbps(49));
    CHECK_THROWS(rig->bitrateMbps(9));
    CHECK_THROWS(rig->fog(FogMode::Off, 256));
    CHECK_SENT(rig, );
    test::answerReads(rig, {{"BIT", "K0"}});
    CHECK_EQ(rig->readBitrate().value_or(""), std::string("K0"));
    CHECK_SENT(rig, "#TPPD2rBIT00");
}

TEST_CASE(recordAndSnapReadFeedback) {
    Rig rig;
    test::answerWrite(rig, "REC", {test::packet("#TPDP2wREC01"), test::packet("#tpDPAwREC1100000007")});
    const auto started = rig->record(RecordAction::Start);
    CHECK(started && started->success && started->fileId == 7);
    CHECK_SENT(rig, "#TPPD2wREC01");
    test::answerWrite(rig, "REC", {test::packet("#tpDPAwREC000000001A")});
    const auto stopped = rig->record(RecordAction::Stop);
    CHECK(stopped && !stopped->success && stopped->fileId == 26);
    CHECK_SENT(rig, "#TPPD2wREC00");
    test::answerWrite(rig, "REC", {});
    CHECK(!rig->record(RecordAction::Toggle, Millis(30)));
    CHECK_SENT(rig, "#TPPD2wREC0A");

    test::answerWrite(rig, "CAP", {test::packet("#tpDPAwCAP11000000FF")});
    const auto shot = rig->snap();
    CHECK(shot && shot->success && shot->fileId == 255);
    CHECK_SENT(rig, "#TPPD2wCAP01");
    test::answerWrite(rig, "CAP", {test::packet("#tpDPAwCAP11ZZZZZZZZ")});
    for (const auto kind : {SnapKind::Visible, SnapKind::Thermal, SnapKind::WithTemperature}) {
        CHECK(!rig->snap(kind, Millis(20)));
    }
    CHECK_SENT(rig, "#TPPD2wCAP02", "#TPPD2wCAP03", "#TPPD2wCAP05");
}

TEST_CASE(isoLevels) {
    Rig rig;
    for (int level = 0; level <= 5; ++level) {
        CHECK(rig->iso(level));
    }
    CHECK_SENT(rig, "#TPPD2wISO00", "#TPPD2wISO01", "#TPPD2wISO02", "#TPPD2wISO03", "#TPPD2wISO04",
               "#TPPD2wISO05");
    CHECK_THROWS(rig->iso(-1));
    CHECK_THROWS(rig->iso(6));
    CHECK_SENT(rig, );
}

TEST_CASE(sdCardCapacity) {
    Rig rig;
    test::answerReads(rig, {{"SDC:00", "01000"}, {"SDC:01", "0E800"}});
    const auto sd = rig->sdInfo();
    CHECK(sd.cardPresent == true && sd.freeMb == 4096 && sd.totalMb == 59392);
    CHECK_SENT(rig, "#TPPD2rSDC00", "#TPPD2rSDC01");
    test::answerReads(rig, {{"SDC", "NNNN"}});
    const auto missing = rig->sdInfo();
    CHECK(missing.cardPresent == false && !missing.freeMb && !missing.totalMb);

    test::answerReads(rig, {});
    const auto silent = rig->sdInfo(Millis(20));
    CHECK(!silent.cardPresent && !silent.freeMb && !silent.totalMb);
}

TEST_CASE(recordingStateRejectsEchoAndReadsRealReply) {
    Rig rig;
    test::answerReads(rig, {{"REC", "01"}});
    CHECK(rig->recordingState() == true);
    CHECK_SENT(rig, "#TPPD2rREC00");

    test::answerWrite(rig, "REC", {test::packet("#TPPD2rREC00")});
    CHECK(!rig->recordingState(Millis(20)));
    CHECK_SENT(rig, "#TPPD2rREC00");
}

TEST_CASE(sdIdenticalRepliesAreNotLostAsDuplicates) {
    // Cả hai câu hỏi trả cùng ID; phản hồi giống hệt nhau không được coi là gói lặp.
    Rig rig;
    test::answerReads(rig, {{"SDC", "0E800"}});
    const auto start = std::chrono::steady_clock::now();
    const auto sd = rig->sdInfo();
    CHECK(sd.freeMb == 59392 && sd.totalMb == 59392);
    CHECK(test::secondsSince(start) < 1.0);
}
