#include "NavRouteLoader.hpp"

#include <cstring>

#include "SDK/Interfaces/IFileSystem.hpp"

namespace Nav {

namespace {

bool endsWithUroute(const char* name) {
    if (!name) {
        return false;
    }
    const size_t len = std::strlen(name);
    if (len < 7) {
        return false;
    }
    const char* ext = name + len - 7;
    return std::strcmp(ext, ".uroute") == 0;
}

void copyAscii(char* dst, size_t dstSize, const char* src, size_t srcLen) {
    if (dstSize == 0) {
        return;
    }
    size_t i = 0;
    while (i + 1 < dstSize && i < srcLen && src[i] != '\0') {
        const unsigned char c = static_cast<unsigned char>(src[i]);
        dst[i] = (c >= 0x20 && c <= 0x7E) ? static_cast<char>(c) : '?';
        ++i;
    }
    dst[i] = '\0';
}

} // namespace

void RouteLibrary::scan(SDK::Interface::IFileSystem& fs) {
    mEntries.clear();
    if (!fs.exist(kRoutesDir)) {
        return;
    }
    auto dir = fs.dir(kRoutesDir);
    if (!dir || !dir->open()) {
        return;
    }

    SDK::Interface::IFileSystem::ObjectInfo info {};
    while (mEntries.size() < kMaxRoutes && dir->readNext(info)) {
        if (info.isDir || !endsWithUroute(info.name)) {
            continue;
        }
        char fullPath[192];
        std::snprintf(fullPath, sizeof(fullPath), "%s/%s", kRoutesDir, info.name);
        auto f = fs.file(fullPath);
        if (!f || !f->open("r")) {
            continue;
        }
        UrouteHeader hdr {};
        size_t bytesRead = 0;
        const bool ok = f->read(reinterpret_cast<char*>(&hdr), sizeof(hdr), bytesRead)
                        && bytesRead == sizeof(hdr);
        f->close();
        if (!ok || !isValidHeader(hdr)) {
            continue;
        }

        RouteEntry entry {};
        copyAscii(entry.filename, sizeof(entry.filename), info.name, std::strlen(info.name));
        copyAscii(entry.name, sizeof(entry.name), hdr.name, sizeof(hdr.name));
        entry.totalDistDm = hdr.totalDistDm;
        entry.ascentM     = hdr.ascentM;
        entry.cueCount    = hdr.numCues;
        entry.hasRoads    = (hdr.flags & kFlagHasOsmRoads) != 0;
        mEntries.push_back(entry);
    }
    dir->close();
}

void RouteData::clear() {
    header = UrouteHeader {};
    trackPts.clear();
    cues.clear();
    roadSegs.clear();
    roadPts.clear();
    trackElevDm.clear();
    climbs.clear();
}

bool RouteData::loadFromMemory(const uint8_t* data, size_t len) {
    clear();
    if (!data || len < sizeof(UrouteHeader) + 4u) {
        return false;
    }

    const size_t payloadLen = len - 4u;
    uint32_t storedCrc = 0;
    std::memcpy(&storedCrc, data + payloadLen, sizeof(storedCrc));
    const uint32_t actualCrc = crc32Compute(data, payloadLen);
    if (storedCrc != actualCrc) {
        return false;
    }

    UrouteHeader hdr {};
    std::memcpy(&hdr, data, sizeof(hdr));
    if (!isValidHeader(hdr)) {
        return false;
    }
    if (len != expectedFileSize(hdr)) {
        return false;
    }

    header = hdr;
    size_t off = sizeof(UrouteHeader);

    trackPts.resize(hdr.numTrackPts);
    const size_t trackBytes = static_cast<size_t>(hdr.numTrackPts) * sizeof(UrouteTrackPt);
    std::memcpy(trackPts.data(), data + off, trackBytes);
    off += trackBytes;

    if (hdr.numCues > 0) {
        cues.resize(hdr.numCues);
        const size_t cueBytes = static_cast<size_t>(hdr.numCues) * sizeof(UrouteCue);
        std::memcpy(cues.data(), data + off, cueBytes);
        off += cueBytes;
    }

    if (hdr.numRoadSegs > 0) {
        roadSegs.resize(hdr.numRoadSegs);
        const size_t segBytes = static_cast<size_t>(hdr.numRoadSegs) * sizeof(UrouteRoadSeg);
        std::memcpy(roadSegs.data(), data + off, segBytes);
        off += segBytes;
    }

    if (hdr.numRoadPts > 0) {
        roadPts.resize(hdr.numRoadPts);
        const size_t ptBytes = static_cast<size_t>(hdr.numRoadPts) * sizeof(UrouteRoadPt);
        std::memcpy(roadPts.data(), data + off, ptBytes);
        off += ptBytes;
    }

    if (hdr.version >= 2 && (hdr.flags & kFlagHasElevation) != 0 && hdr.numTrackPts > 0) {
        trackElevDm.resize(hdr.numTrackPts);
        const size_t elevBytes = static_cast<size_t>(hdr.numTrackPts) * sizeof(int16_t);
        std::memcpy(trackElevDm.data(), data + off, elevBytes);
        off += elevBytes;
    }

    if (hdr.version >= 2 && hdr.numClimbs > 0) {
        climbs.resize(hdr.numClimbs);
        const size_t climbBytes = static_cast<size_t>(hdr.numClimbs) * sizeof(UrouteClimb);
        std::memcpy(climbs.data(), data + off, climbBytes);
    }

    return true;
}

bool RouteData::loadFromFile(SDK::Interface::IFileSystem& fs, const char* filename) {
    clear();
    if (!filename || filename[0] == '\0') {
        return false;
    }
    char fullPath[192];
    std::snprintf(fullPath, sizeof(fullPath), "%s/%s", RouteLibrary::kRoutesDir, filename);
    auto f = fs.file(fullPath);
    if (!f || !f->open("r")) {
        return false;
    }

    UrouteHeader hdr {};
    size_t bytesRead = 0;
    if (!f->read(reinterpret_cast<char*>(&hdr), sizeof(hdr), bytesRead) || bytesRead != sizeof(hdr)) {
        f->close();
        return false;
    }
    if (!isValidHeader(hdr)) {
        f->close();
        return false;
    }

    const size_t totalSize = expectedFileSize(hdr);
    if (totalSize > 256u * 1024u) {
        f->close();
        return false;
    }

    std::vector<uint8_t> buf(totalSize);
    std::memcpy(buf.data(), &hdr, sizeof(hdr));
    const size_t remaining = totalSize - sizeof(hdr);
    size_t remRead = 0;
    const bool ok = f->read(reinterpret_cast<char*>(buf.data() + sizeof(hdr)), remaining, remRead)
                    && remRead == remaining;
    f->close();
    if (!ok) {
        return false;
    }

    return loadFromMemory(buf.data(), buf.size());
}

} // namespace Nav
