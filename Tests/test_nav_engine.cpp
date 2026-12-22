#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "NavEngine.hpp"
#include "NavFormat.hpp"
#include "NavRouteLoader.hpp"
#include "Settings.hpp"
#include "SDK/Metrics/MonotonicCounter.hpp"

namespace {

int gPassed = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,     \
                         #cond);                                             \
            return 1;                                                        \
        }                                                                    \
    } while (0)

std::vector<uint8_t> buildSampleUroute() {
    const double originLat = 45.10000;
    const double originLon = -64.50000;
    const int32_t originLatE7 = static_cast<int32_t>(std::llround(originLat * 1e7));
    const int32_t originLonE7 = static_cast<int32_t>(std::llround(originLon * 1e7));
    const uint16_t cosLatQ15 = static_cast<uint16_t>(std::llround(std::cos(originLat * 0.017453292519943295) * 32768.0));

    Nav::UrouteHeader hdr {};
    std::memcpy(hdr.magic, Nav::kMagic, 4);
    hdr.version = Nav::kFormatVersion;
    hdr.flags = Nav::kFlagHasOsmRoads | Nav::kFlagHasCoursePoints;
    hdr.routeIdHash = 0x12345678u;
    hdr.originLatE7 = originLatE7;
    hdr.originLonE7 = originLonE7;
    hdr.cosLatQ15 = cosLatQ15;
    hdr.totalDistDm = 2000u; // 200.0 m
    hdr.ascentM = 12;
    hdr.descentM = 4;
    hdr.numTrackPts = 3;
    hdr.numCues = 1;
    hdr.numRoadSegs = 1;
    hdr.numRoadPts = 2;
    std::strncpy(hdr.name, "Pine Trail Test", sizeof(hdr.name) - 1);

    Nav::UrouteTrackPt t0 { 0, 0, 0 };
    Nav::UrouteTrackPt t1 { 0, 1000, 1000 };    // 100 m north
    Nav::UrouteTrackPt t2 { 1000, 1000, 2000 }; // 100 m east

    Nav::UrouteCue c0 {};
    c0.distDm = 1000;
    c0.xDm = 0;
    c0.yDm = 1000;
    c0.trackIdx = 1;
    c0.turnType = static_cast<uint8_t>(Nav::TurnType::Right);
    c0.flags = 1;
    std::strncpy(c0.text, "Turn right onto Pine Trail", sizeof(c0.text) - 1);

    Nav::UrouteRoadSeg s0 {};
    s0.startPt = 0;
    s0.ptCount = 2;
    s0.roadClass = static_cast<uint8_t>(Nav::RoadClass::Path);
    s0.minXDm = 0;
    s0.minYDm = 1000;
    s0.maxXDm = 1000;
    s0.maxYDm = 1000;

    Nav::UrouteRoadPt r0 { 0, 1000 };
    Nav::UrouteRoadPt r1 { 1000, 1000 };

    std::vector<uint8_t> buf;
    auto append = [&](const void* p, size_t n) {
        const auto* b = static_cast<const uint8_t*>(p);
        buf.insert(buf.end(), b, b + n);
    };
    append(&hdr, sizeof(hdr));
    append(&t0, sizeof(t0));
    append(&t1, sizeof(t1));
    append(&t2, sizeof(t2));
    append(&c0, sizeof(c0));
    append(&s0, sizeof(s0));
    append(&r0, sizeof(r0));
    append(&r1, sizeof(r1));

    const uint32_t crc = Nav::crc32Compute(buf.data(), buf.size());
    append(&crc, sizeof(crc));
    return buf;
}

int testSettingsDefaults() {
    Settings s {};
    CHECK(s.soundsEn == false);
    CHECK(s.vibroEn == true);
    CHECK(s.mapZoomMode == 0);
    ++gPassed;
    return 0;
}

int testUrouteDecodeAndCrc() {
    auto bytes = buildSampleUroute();
    Nav::RouteData route;
    CHECK(route.loadFromMemory(bytes.data(), bytes.size()));
    CHECK(route.valid());
    CHECK(std::strcmp(route.header.name, "Pine Trail Test") == 0);
    CHECK(route.trackPts.size() == 3);
    CHECK(route.cues.size() == 1);
    CHECK(route.cues[0].turnType == static_cast<uint8_t>(Nav::TurnType::Right));
    CHECK(route.roadSegs.size() == 1);
    CHECK(route.roadPts.size() == 2);

    // Corrupting a byte must fail CRC verification.
    bytes[12] ^= 0xFF;
    CHECK(!route.loadFromMemory(bytes.data(), bytes.size()));
    ++gPassed;
    return 0;
}

int testNavEngineCueOffCourseAndZoom() {
    auto bytes = buildSampleUroute();
    Nav::RouteData route;
    CHECK(route.loadFromMemory(bytes.data(), bytes.size()));

    Nav::NavEngine engine;
    engine.reset(&route);
    CHECK(engine.snapshot().zoomRadiusM == Nav::NavEngine::kZoomCruiseM);

    // Move straight north to ~55 m (within 55 m of turn at 100 m): cue alert + auto-zoom close!
    const double latAt55m = 45.10000 + (55.0 / 111319.4908);
    auto ev1 = engine.update(latAt55m, -64.50000, 3.0f, true);
    CHECK(ev1.turnAlertFired);
    CHECK(ev1.alert.turnType == static_cast<uint8_t>(Nav::TurnType::Right));
    CHECK(engine.snapshot().zoomRadiusM == Nav::NavEngine::kZoomCloseM);

    // Manual zoom override to 500 m.
    engine.setZoomMode(Nav::MapZoomMode::M500);
    auto evZoom = engine.update(latAt55m, -64.50000, 3.0f, true);
    (void)evZoom;
    CHECK(engine.snapshot().zoomRadiusM == 500);

    // Move ~60 m west of route for 3 consecutive ticks -> off-course triggers with east return bearing (~90 deg).
    const double cosLat = std::cos(45.10000 * 0.017453292519943295);
    const double lonOff = -64.50000 - (60.0 / (111319.4908 * cosLat));
    CHECK(!engine.update(latAt55m, lonOff, 3.0f, true).offCourseEntered);
    CHECK(!engine.update(latAt55m, lonOff, 3.0f, true).offCourseEntered);
    auto evOff = engine.update(latAt55m, lonOff, 3.0f, true);
    CHECK(evOff.offCourseEntered);
    CHECK(engine.snapshot().offCourse);
    CHECK(engine.snapshot().returnBearingDeg > 60.0f && engine.snapshot().returnBearingDeg < 120.0f);

    // Return to route -> clears off-course.
    auto evBack = engine.update(latAt55m, -64.50000, 3.0f, true);
    CHECK(evBack.backOnCourse);
    CHECK(!engine.snapshot().offCourse);

    ++gPassed;
    return 0;
}

int testNavEngineOutAndBackAndLoop() {
    const double originLat = 45.10000;
    const double originLon = -64.50000;
    const int32_t originLatE7 = static_cast<int32_t>(std::llround(originLat * 1e7));
    const int32_t originLonE7 = static_cast<int32_t>(std::llround(originLon * 1e7));
    const uint16_t cosLatQ15 = static_cast<uint16_t>(std::llround(std::cos(originLat * 0.017453292519943295) * 32768.0));

    // Out-and-back (0->200m N), loop (200m N -> 100m E -> 100m S -> 100m W back to 200m N), return (200m N -> 0 S).
    Nav::UrouteTrackPt track[] = {
        {    0,    0,    0 }, // 0: start
        {    0, 2000, 2000 }, // 1: stem north / loop entry
        { 1000, 2000, 3000 }, // 2: east
        { 1000, 3000, 4000 }, // 3: north
        {    0, 3000, 5000 }, // 4: west
        {    0, 2000, 6000 }, // 5: back at stem junction
        {    0,    0, 8000 }, // 6: back at start
    };
    Nav::UrouteCue cues[] = {
        { 2000,    0, 2000, 1, static_cast<uint8_t>(Nav::TurnType::Right), 1, "Right into loop" },
        { 6000,    0, 2000, 5, static_cast<uint8_t>(Nav::TurnType::Left),  1, "Left to finish" },
    };

    Nav::UrouteHeader hdr {};
    std::memcpy(hdr.magic, Nav::kMagic, 4);
    hdr.version = Nav::kFormatVersion;
    hdr.routeIdHash = 0xAABBCCDDu;
    hdr.originLatE7 = originLatE7;
    hdr.originLonE7 = originLonE7;
    hdr.cosLatQ15 = cosLatQ15;
    hdr.totalDistDm = 8000u;
    hdr.numTrackPts = 7;
    hdr.numCues = 2;
    std::strncpy(hdr.name, "OutBack Loop", sizeof(hdr.name) - 1);

    std::vector<uint8_t> buf;
    auto append = [&](const void* p, size_t n) {
        const auto* b = static_cast<const uint8_t*>(p);
        buf.insert(buf.end(), b, b + n);
    };
    append(&hdr, sizeof(hdr));
    append(track, sizeof(track));
    append(cues, sizeof(cues));
    const uint32_t crc = Nav::crc32Compute(buf.data(), buf.size());
    append(&crc, sizeof(crc));

    Nav::RouteData route;
    CHECK(route.loadFromMemory(buf.data(), buf.size()));

    Nav::NavEngine engine;
    engine.reset(&route);

    auto latAtM = [&](double northM) { return originLat + northM / 111319.4908; };
    auto lonAtM = [&](double eastM) {
        const double cosLat = std::cos(originLat * 0.017453292519943295);
        return originLon + eastM / (111319.4908 * cosLat);
    };

    // Outbound leg heading north: must stay on segment 0 (never jump to return leg segment 5).
    engine.update(latAtM(10.0), lonAtM(0.0), 3.0f, true);
    engine.update(latAtM(80.0), lonAtM(0.0), 3.0f, true);
    CHECK(engine.snapshot().routeIdx == 0);
    CHECK(engine.snapshot().distRemainingM > 650.0f);

    // Approach loop entry cue at 200 m -> Right turn alert fires.
    auto ev1 = engine.update(latAtM(155.0), lonAtM(0.0), 3.0f, true);
    CHECK(ev1.turnAlertFired);
    CHECK(ev1.alert.turnType == static_cast<uint8_t>(Nav::TurnType::Right));

    // Walk around loop.
    engine.update(latAtM(200.0), lonAtM(50.0), 3.0f, true);
    engine.update(latAtM(250.0), lonAtM(100.0), 3.0f, true);
    engine.update(latAtM(300.0), lonAtM(50.0), 3.0f, true);
    engine.update(latAtM(295.0), lonAtM(0.0), 3.0f, true);
    engine.update(latAtM(275.0), lonAtM(0.0), 3.0f, true);

    // Return south back into stem junction -> Left turn alert fires and snaps to return leg.
    auto ev2 = engine.update(latAtM(255.0), lonAtM(0.0), 3.0f, true);
    CHECK(ev2.turnAlertFired);
    CHECK(ev2.alert.turnType == static_cast<uint8_t>(Nav::TurnType::Left));

    // Running south on the stem must snap to segment 5 (return leg).
    engine.update(latAtM(150.0), lonAtM(0.0), 3.0f, true);
    CHECK(engine.snapshot().routeIdx == 5);
    CHECK(engine.snapshot().distRemainingM < 200.0f);

    ++gPassed;
    return 0;
}

int testDistanceCounterPauseBeforeFirstSample() {
    // Mirrors the Service.cpp handleSensorsData() guard:
    // never let MonotonicCounter seat its initial odometer base while paused.
    SDK::Metric::MonotonicCounter<float> counter;
    counter.init();
    counter.reset();

    auto feedGpsDistance = [&](bool active, bool paused, float odometerM) {
        if (active || (paused && counter.isValid())) {
            counter.add(odometerM);
        }
    };

    // Start, then pause immediately before any GpsDistance sample arrives.
    counter.pause();

    // Pre-run odometer sample arrives while paused (must be ignored until resume).
    feedGpsDistance(false, true, 3046.59f);
    CHECK(!counter.isValid());

    // Resume and receive initial odometer base + 5477.9 m of running.
    counter.resume();
    feedGpsDistance(true, false, 3046.59f);
    CHECK(counter.isValid());
    feedGpsDistance(true, false, 3046.59f + 5477.9f);
    CHECK(std::fabs(counter.getValueActive() - 5477.9f) < 0.01f);

    // Normal mid-run pause after base is seated must still exclude paused movement.
    counter.pause();
    feedGpsDistance(false, true, 3046.59f + 5477.9f + 125.0f);
    counter.resume();
    feedGpsDistance(true, false, 3046.59f + 5477.9f + 125.0f + 100.0f);
    CHECK(std::fabs(counter.getValueActive() - 5577.9f) < 0.01f);

    ++gPassed;
    return 0;
}

} // namespace

int main() {
    if (testSettingsDefaults() != 0) return 1;
    if (testUrouteDecodeAndCrc() != 0) return 1;
    if (testNavEngineCueOffCourseAndZoom() != 0) return 1;
    if (testNavEngineOutAndBackAndLoop() != 0) return 1;
    if (testDistanceCounterPauseBeforeFirstSample() != 0) return 1;
    std::printf("PASS: %d/5 NavEngine tests\n", gPassed);
    return 0;
}
