/**
 * @file events.cpp
 * @brief Empfang der Events der Kamera.
 */
#include "events.h"

#include "error.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <string>

namespace gtwlib {

using namespace gentl;

namespace {

constexpr uint64_t waitSliceMs = 50;  // so schnell wirkt stop
constexpr size_t defaultSize = 4096;  // falls der Producer die Höchstgröße nicht nennt
constexpr size_t largestSize = 1 << 20;

}

Events::~Events() {
    const std::lock_guard<std::mutex> guard(control);
    end();
}

void Events::start() {
    const std::lock_guard<std::mutex> guard(control);
    if (event) return;
    if (!api.EventGetDataInfo) throw Failure(GTW_ERR_UNSUPPORTED, "The producer does not deliver camera events (EventGetDataInfo is missing)");
    check(api, api.GCRegisterEvent(device, eventRemoteDevice, &event), "GCRegisterEvent");
    maxSize = 0;
    size_t size = sizeof maxSize;
    DataType type = typeUnknown;
    if (!api.EventGetInfo || api.EventGetInfo(event, eventSizeMax, &type, &maxSize, &size) != errSuccess || maxSize == 0) maxSize = defaultSize;
    maxSize = std::min(maxSize, largestSize);
    const std::lock_guard<std::mutex> lock(mutex);
    running = true;
}

void Events::stop() {
    const std::lock_guard<std::mutex> guard(control);
    end();
}

void Events::end() {
    if (!event) return;
    {
        std::unique_lock<std::mutex> lock(mutex);
        running = false;
        idle.wait(lock, [this] { return waiting == 0; });
    }
    api.GCUnregisterEvent(device, eventRemoteDevice);
    event = nullptr;
}

CameraEvent Events::wait(uint32_t timeoutMs) {
    using Clock = std::chrono::steady_clock;
    const auto begin = Clock::now();
    {
        const std::lock_guard<std::mutex> lock(mutex);
        if (!running) throw Failure(GTW_ERR_NOT_RUNNING, "gtw_start_events was not called");
        ++waiting;
    }
    struct Leave {
        Events& e;
        ~Leave() {
            const std::lock_guard<std::mutex> lock(e.mutex);
            --e.waiting;
            e.idle.notify_all();
        }
    } leave{*this};

    std::vector<unsigned char> raw(maxSize);
    for (;;) {
        {
            const std::lock_guard<std::mutex> lock(mutex);
            if (!running) throw Failure(GTW_ERR_ABORTED, "gtw_stop_events was called while waiting");
        }
        uint64_t slice = waitSliceMs;
        if (timeoutMs != GTW_INFINITE) {
            const auto passed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count();
            slice = passed >= timeoutMs ? 0 : std::min<uint64_t>(waitSliceMs, timeoutMs - static_cast<uint64_t>(passed));
        }
        const std::lock_guard<std::mutex> lock(receive);
        size_t size = raw.size();
        const Error rc = api.EventGetData(event, raw.data(), &size, slice);
        if (rc == errTimeout) {
            if (slice == 0) throw Failure(GTW_ERR_TIMEOUT, "No event within " + std::to_string(timeoutMs) + " ms");
            continue;
        }
        check(api, rc, "EventGetData");
        return parse(raw, std::min(size, raw.size()));
    }
}

CameraEvent Events::parse(const std::vector<unsigned char>& raw, size_t size) const {
    CameraEvent result;
    DataType type = typeUnknown;
    size_t n = sizeof result.id;
    if (api.EventGetDataInfo(event, raw.data(), size, eventDataNumericId, &type, &result.id, &n) != errSuccess || n != sizeof result.id) {
        // Ältere Producer liefern die Nummer nur als hexadezimalen Text.
        char text[64] = "";
        n = sizeof text - 1;
        check(api, api.EventGetDataInfo(event, raw.data(), size, eventDataId, &type, text, &n), "EventGetDataInfo");
        char* end = nullptr;
        result.id = std::strtoull(text, &end, 16);
        if (end == text) throw Failure(GTW_ERR_INVALID_DATA, std::string("Event with an unreadable number: ") + text);
    }
    n = 0;
    if (api.EventGetDataInfo(event, raw.data(), size, eventDataValue, &type, nullptr, &n) == errSuccess && n > 0 && n <= largestSize) {
        result.data.resize(n);
        check(api, api.EventGetDataInfo(event, raw.data(), size, eventDataValue, &type, result.data.data(), &n), "EventGetDataInfo");
        result.data.resize(std::min(n, result.data.size()));
    }
    return result;
}

}
