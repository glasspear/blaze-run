#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "NavEngine.hpp"
#include "NavFormat.hpp"
#include "NavRouteLoader.hpp"
#include "Settings.hpp"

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

} // namespace

int main() {
    if (testSettingsDefaults() != 0) return 1;
    if (testUrouteDecodeAndCrc() != 0) return 1;
    if (testNavEngineCueOffCourseAndZoom() != 0) return 1;
    std::printf("PASS: %d/3 NavEngine tests\n", gPassed);
    return 0;
}
