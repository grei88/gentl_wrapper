/**
 * @file stream.cpp
 * @brief Bildaufnahme: Buffer, Start, Stop, Warten und Angaben je Bild.
 */
#include "stream.h"

#include "error.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace gtwlib {

using namespace gentl;

namespace {

constexpr uint32_t defaultBuffers = 8;
constexpr uint32_t maxBuffers = 10000;
constexpr uint64_t waitSliceMs = 50;  // so schnell wirken cancelWait und stop
constexpr size_t memoryAlignment = 4096;

bool hasFeature(NodeMap& map, const char* name) {
    try {
        return canRead(map.access(map.find(name)));
    } catch (const Failure&) {
        return false;
    }
}

}

uint64_t missingFrames(uint64_t previous, uint64_t current) {
    if (current > previous) return current - previous - 1;
    // Überlauf des 16-Bit-Zählers, die 0 wird ausgelassen. Sonst hat die Kamera neu zu zählen begonnen.
    if (previous <= 0xFFFF && previous >= 0xF000 && current <= 0x0FFF) return 0xFFFF - previous + (current > 0 ? current - 1 : 0);
    return 0;
}

template <class T>
bool Stream::streamInfo(Cmd cmd, T& value) const {
    DataType type = typeUnknown;
    size_t size = sizeof value;
    T v{};
    if (!api.DSGetInfo || api.DSGetInfo(stream, cmd, &type, &v, &size) != errSuccess || size != sizeof value) return false;
    value = v;
    return true;
}

template <class T>
bool Stream::bufferInfo(Handle buffer, Cmd cmd, T& value) const {
    DataType type = typeUnknown;
    size_t size = sizeof value;
    T v{};
    if (api.DSGetBufferInfo(stream, buffer, cmd, &type, &v, &size) != errSuccess || size != sizeof value) return false;
    value = v;
    return true;
}

Stream::Stream(const Api& a, Handle device, WithFeatures w, std::function<void()> p) : api(a), withFeatures(std::move(w)), prepare(std::move(p)) {
    uint32_t count = 0;
    check(api, api.DevGetNumDataStreams(device, &count), "DevGetNumDataStreams");
    if (count == 0) throw Failure(GTW_ERR_UNSUPPORTED, "The camera has no data stream");
    size_t size = 0;
    check(api, api.DevGetDataStreamID(device, 0, nullptr, &size), "DevGetDataStreamID");
    std::vector<char> id(size + 1, '\0');
    check(api, api.DevGetDataStreamID(device, 0, id.data(), &size), "DevGetDataStreamID");
    check(api, api.DevOpenDataStream(device, id.data(), &stream), "DevOpenDataStream");
    try {
        check(api, api.GCRegisterEvent(stream, eventNewBuffer, &event), "GCRegisterEvent");
    } catch (...) {
        api.DSClose(stream);
        throw;
    }
}

Stream::~Stream() {
    const std::lock_guard<std::mutex> guard(control);
    shutDown();
    api.GCUnregisterEvent(stream, eventNewBuffer);
    api.DSClose(stream);
}

size_t Stream::payloadSize() {
    Bool8 defined = 0;
    size_t size = 0;
    if (streamInfo(streamDefinesPayloadSize, defined) && defined && streamInfo(streamPayloadSize, size) && size > 0) return size;
    int64_t value = 0;
    withFeatures([&](NodeMap& map) { value = map.getInt(map.find("PayloadSize")); });
    if (value <= 0) throw Failure(GTW_ERR_INVALID_DATA, "PayloadSize of the camera is " + std::to_string(value));
    return static_cast<size_t>(value);
}

void Stream::lockParameters(bool locked) {
    withFeatures([&](NodeMap& map) {
        if (!hasFeature(map, "TLParamsLocked")) return;
        map.setInt(map.find("TLParamsLocked"), locked ? 1 : 0);
        parametersLocked = locked;
    });
}

void Stream::command(const char* name) {
    withFeatures([&](NodeMap& map) { map.execute(map.find(name)); });
}

void Stream::announce(uint32_t count, size_t size) {
    size_t alignment = 0;
    if (!streamInfo(streamBufferAlignment, alignment) || alignment < memoryAlignment) alignment = memoryAlignment;
    bool ownMemory = !api.DSAllocAndAnnounceBuffer;
    for (uint32_t i = 0; i < count; ++i) {
        auto frame = std::make_unique<gtw_frame>();
        frame->stream = this;
        if (!ownMemory) {
            // Bevorzugt, weil der Producer die Anforderungen seiner Hardware an den Speicher selbst kennt.
            const Error rc = api.DSAllocAndAnnounceBuffer(stream, size, frame.get(), &frame->handle);
            if (rc == errNotImplemented && i == 0) ownMemory = true;
            else check(api, rc, "DSAllocAndAnnounceBuffer");
        }
        if (ownMemory) {
            frame->memory.resize(size + alignment - 1);
            const auto address = reinterpret_cast<uintptr_t>(frame->memory.data());
            void* const aligned = frame->memory.data() + (alignment - address % alignment) % alignment;
            check(api, api.DSAnnounceBuffer(stream, aligned, size, frame.get(), &frame->handle), "DSAnnounceBuffer");
        }
        const Handle handle = frame->handle;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            frames.push_back(std::move(frame));
        }
        check(api, api.DSQueueBuffer(stream, handle), "DSQueueBuffer");
    }
}

void Stream::start(uint32_t bufferCount) {
    const std::lock_guard<std::mutex> guard(control);
    {
        const std::lock_guard<std::mutex> lock(mutex);
        if (running) throw Failure(GTW_ERR_BUSY, "Acquisition is already running");
        cancelled = hasPrevious = false;
        releaseProblem.clear();
    }
    prepare();
    try {
        // Zuerst sperren, damit sich die Bildgröße ab hier nicht mehr ändern kann.
        lockParameters(true);
        withFeatures([&](NodeMap& map) {
            const auto read = [&](const char* name) { return hasFeature(map, name) ? static_cast<uint64_t>(map.getInt(map.find(name))) : 0; };
            format = {read("Width"), read("Height"), read("PixelFormat")};
        });
        size_t minimum = 0;
        streamInfo(streamBufferAnnounceMin, minimum);
        const uint32_t count = std::max(bufferCount ? bufferCount : defaultBuffers, static_cast<uint32_t>(std::min<size_t>(minimum, maxBuffers)));
        if (count > maxBuffers) throw Failure(GTW_ERR_INVALID_ARGUMENT, "Too many buffers, the limit is " + std::to_string(maxBuffers));
        announce(count, payloadSize());
        check(api, api.DSStartAcquisition(stream, startDefault, infinite), "DSStartAcquisition");
        hostStarted = true;
        cameraStarted = true;  // auch nach einem Fehler: Der Befehl kann angekommen sein
        command("AcquisitionStart");
        const std::lock_guard<std::mutex> lock(mutex);
        running = true;
    } catch (...) {
        shutDown();
        throw;
    }
}

// Jeder Schritt läuft auch dann, wenn ein früherer scheitert, zum Beispiel bei gezogenem Kabel.
std::unique_ptr<Failure> Stream::shutDown() {
    std::unique_ptr<Failure> first;
    const auto attempt = [&](const std::function<void()>& step) {
        try {
            step();
        } catch (const Failure& e) {
            if (!first) first = std::make_unique<Failure>(e);
        } catch (const std::exception& e) {
            if (!first) first = std::make_unique<Failure>(GTW_ERR_INTERNAL, e.what());
        }
    };
    {
        std::unique_lock<std::mutex> lock(mutex);
        running = false;
        idle.wait(lock, [this] { return waiting == 0; });
    }
    if (cameraStarted) attempt([&] { command("AcquisitionStop"); });
    cameraStarted = false;
    if (hostStarted) {
        attempt([&] {
            const Error rc = api.DSStopAcquisition(stream, stopDefault);
            if (rc != errSuccess && rc != errResourceInUse) check(api, rc, "DSStopAcquisition");  // in use: hatte schon von selbst gestoppt
        });
    }
    hostStarted = false;
    std::vector<std::unique_ptr<gtw_frame>> old;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        old.swap(frames);
        borrowed = 0;
    }
    if (!old.empty()) attempt([&] { check(api, api.DSFlushQueue(stream, flushAllDiscard), "DSFlushQueue"); });
    for (auto& frame : old) {
        attempt([&] {
            const Error rc = api.DSRevokeBuffer(stream, frame->handle, nullptr, nullptr);
            // Der Producer kann noch in den Speicher schreiben. Lieber ein Leck als fremden Speicher zerstören.
            if (rc != errSuccess && !frame->memory.empty()) static_cast<void>(new std::vector<unsigned char>(std::move(frame->memory)));
            check(api, rc, "DSRevokeBuffer");
        });
    }
    if (parametersLocked) attempt([&] { lockParameters(false); });
    parametersLocked = false;
    return first;
}

void Stream::stop() {
    const std::lock_guard<std::mutex> guard(control);
    {
        const std::lock_guard<std::mutex> lock(mutex);
        if (!running) return;
        if (borrowed) throw Failure(GTW_ERR_BUSY, std::to_string(borrowed) + " frame(s) not yet returned with gtw_frame_release");
        running = false;  // ab jetzt gibt wait kein Bild mehr heraus
    }
    if (const auto problem = shutDown()) throw Failure(*problem);
}

void Stream::cancelWait() {
    const std::lock_guard<std::mutex> lock(mutex);
    cancelled = true;
}

gtw_frame* Stream::wait(uint32_t timeoutMs) {
    using Clock = std::chrono::steady_clock;
    const auto begin = Clock::now();
    std::unique_lock<std::mutex> lock(mutex);
    if (!running) throw Failure(GTW_ERR_NOT_RUNNING, "Acquisition is not running");
    ++waiting;
    struct Leave {  // die Sperre ist an jeder Ausstiegsstelle gehalten
        Stream& s;
        ~Leave() {
            --s.waiting;
            s.idle.notify_all();
        }
    } leave{*this};

    for (;;) {
        if (!running) throw Failure(GTW_ERR_ABORTED, "Acquisition was stopped while waiting");
        if (cancelled) {
            cancelled = false;
            throw Failure(GTW_ERR_ABORTED, "Waiting was cancelled");
        }
        if (!releaseProblem.empty()) {
            const std::string text = std::move(releaseProblem);
            releaseProblem.clear();
            throw Failure(GTW_ERR_PRODUCER, text);
        }

        uint64_t slice = waitSliceMs;
        if (timeoutMs != GTW_INFINITE) {
            const auto passed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count();
            slice = passed >= timeoutMs ? 0 : std::min<uint64_t>(waitSliceMs, timeoutMs - static_cast<uint64_t>(passed));
        }
        const auto timeout = [&] { return Failure(GTW_ERR_TIMEOUT, "No frame within " + std::to_string(timeoutMs) + " ms"); };
        // Nur ein Thread empfängt und verbucht. Sonst könnten sich Bilder überholen und lost_frames falsche Lücken melden.
        if (receiving) {
            if (slice == 0) throw timeout();
            idle.wait_for(lock, std::chrono::milliseconds(slice));
            continue;
        }
        receiving = true;
        lock.unlock();
        NewBufferData data{};
        size_t size = sizeof data;
        const Error rc = api.EventGetData(event, &data, &size, slice);
        lock.lock();
        receiving = false;
        idle.notify_all();
        if (rc == errTimeout) {
            if (slice == 0) throw timeout();
            continue;
        }
        check(api, rc, "EventGetData");

        const auto it = std::find_if(frames.begin(), frames.end(), [&](const auto& f) { return f->handle == data.buffer; });
        if (it == frames.end() || (*it)->borrowed) continue;  // Meldung zu einem Buffer einer früheren Aufnahme
        if (!running) continue;
        gtw_frame& frame = **it;
        frame.borrowed = true;
        ++borrowed;
        readInfo(frame);
        if (frame.info.has_frame_id) {
            if (hasPrevious) frame.info.lost_frames = missingFrames(previousId, frame.info.frame_id);
            previousId = frame.info.frame_id;
            hasPrevious = true;
        }
        return &frame;
    }
}

void Stream::readInfo(gtw_frame& frame) const {
    gtw_frame_info info{};
    const Handle h = frame.handle;
    void* base = nullptr;
    if (!bufferInfo(h, bufferBase, base) && !frame.memory.empty()) base = frame.memory.data();
    size_t size = 0, filled = 0, offset = 0, value = 0;
    bufferInfo(h, bufferSize, size);
    // SIZE_FILLED ist bei manchen Producern unbrauchbar groß, deshalb gegen SIZE begrenzen.
    if (!bufferInfo(h, bufferSizeFilled, filled) || filled > size) filled = size;
    if (!bufferInfo(h, bufferImageOffset, offset) || offset > filled) offset = 0;
    info.data = base ? static_cast<const unsigned char*>(base) + offset : nullptr;
    info.size = base ? filled - offset : 0;
    frame.base = static_cast<const unsigned char*>(base);
    frame.filled = base ? filled : 0;

    info.width = static_cast<uint32_t>(bufferInfo(h, bufferWidth, value) && value ? value : format.width);
    info.height = static_cast<uint32_t>(bufferInfo(h, bufferHeight, value) && value ? value : format.height);
    if (bufferInfo(h, bufferOffsetX, value)) info.offset_x = static_cast<uint32_t>(value);
    if (bufferInfo(h, bufferOffsetY, value)) info.offset_y = static_cast<uint32_t>(value);
    if (bufferInfo(h, bufferPaddingX, value)) info.padding_x = static_cast<uint32_t>(value);

    uint64_t pixelFormat = 0, space = pixelFormatUnknown;
    const bool known = bufferInfo(h, bufferPixelFormat, pixelFormat) && pixelFormat;
    // GigE-Vision-Werte sind Teil der PFNC. Andere Zählweisen werden durch den Wert aus der Kamera ersetzt.
    if (!bufferInfo(h, bufferPixelFormatNamespace, space)) space = pixelFormatUnknown;
    const bool pfnc = space == pixelFormatGev || space == pixelFormatPfnc32 || space == pixelFormatUnknown;
    info.pixel_format = static_cast<uint32_t>(known && (pfnc || !format.pixelFormat) ? pixelFormat : format.pixelFormat);
    const uint64_t lineBits = static_cast<uint64_t>(info.width) * (info.pixel_format >> 16 & 0xFF);
    if (lineBits && lineBits % 8 == 0) info.stride = static_cast<size_t>(lineBits / 8) + info.padding_x;

    info.has_frame_id = bufferInfo(h, bufferFrameId, info.frame_id) ? 1 : 0;
    bufferInfo(h, bufferTimestamp, info.timestamp);
    Bool8 incomplete = 0;
    info.is_incomplete = bufferInfo(h, bufferIsIncomplete, incomplete) && incomplete ? 1 : 0;
    frame.info = info;
}

std::vector<Chunk> Stream::chunks(const gtw_frame& frame) const {
    if (!frame.base) return {};
    size_t count = 0;
    Error rc = api.DSGetBufferChunkData ? api.DSGetBufferChunkData(stream, frame.handle, nullptr, &count) : errNotImplemented;
    if (rc == errNoData) return {};
    if (rc == errNotImplemented) {
        Bool8 contains = 0;
        if (bufferInfo(frame.handle, bufferContainsChunks, contains) && !contains) return {};
        char type[32] = "";
        size_t size = sizeof type - 1;
        DataType dataType = typeUnknown;
        api.DSGetBufferInfo(stream, frame.handle, bufferTlType, &dataType, type, &size);
        return splitChunks(frame.base, frame.filled, std::strcmp(type, "U3V") != 0);
    }
    check(api, rc, "DSGetBufferChunkData");
    if (count > 10000) throw Failure(GTW_ERR_INVALID_DATA, "DSGetBufferChunkData: implausible count " + std::to_string(count));
    std::vector<ChunkData> raw(count);
    if (count) check(api, api.DSGetBufferChunkData(stream, frame.handle, raw.data(), &count), "DSGetBufferChunkData");
    raw.resize(std::min(count, raw.size()));
    std::vector<Chunk> result;
    for (const ChunkData& c : raw) {
        const auto offset = static_cast<size_t>(c.offset);
        if (c.offset < 0 || offset > frame.filled || c.length > frame.filled - offset) throw Failure(GTW_ERR_INVALID_DATA, "Chunk is outside the frame");
        result.push_back({c.id, frame.base + offset, c.length});
    }
    return result;
}

void Stream::withChunks(const gtw_frame& frame, const std::function<void(NodeMap&)>& action) const {
    const std::vector<Chunk> list = chunks(frame);
    withFeatures([&](NodeMap& map) {
        const NodeMap::ChunkScope scope(map, list);
        action(map);
    });
}

void Stream::release(gtw_frame* frame) {
    const std::lock_guard<std::mutex> lock(mutex);
    if (!frame->borrowed) return;
    frame->borrowed = false;
    --borrowed;
    try {
        check(api, api.DSQueueBuffer(stream, frame->handle), "DSQueueBuffer");
    } catch (const Failure& e) {
        if (releaseProblem.empty()) releaseProblem = e.what();  // meldet der nächste Aufruf von wait
    }
}

}
