/**
 * @file mock_producer.cpp
 * @brief Producer ohne Hardware: zwei Interfaces, am ersten zwei Kameras, am zweiten noch einmal die erste davon.
 */
#include "mock_producer.h"

#include "gentl_abi.h"

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

/** @cond */
#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif
#define GC EXPORT Error GTW_GENTL_CALL

using namespace gtwlib::gentl;

namespace {

Mock mock;
int systemMark, interfaceMark[2], deviceMark, portMark, streamMark;
bool isModule(Handle h) { return h == &systemMark || h == &interfaceMark[0] || h == &interfaceMark[1] || h == &deviceMark || h == &streamMark; }
thread_local Error lastCode = 0;

Error fail(Error code) { return lastCode = code; }
Error misuse() {
    ++mock.misuse;
    return fail(errInvalidHandle);
}

Error deliver(DataType t, const void* value, size_t need, DataType* type, void* buffer, size_t* size) {
    if (type) *type = t;
    if (buffer && *size < need) return fail(errBufferTooSmall);
    if (buffer) std::memcpy(buffer, value, need);
    *size = need;
    return errSuccess;
}
Error deliver(const std::string& s, DataType* type, void* buffer, size_t* size) {
    return deliver(typeString, s.c_str(), s.size() + 1, type, buffer, size);
}

int interfaceIndex(Handle h) { return h == &interfaceMark[0] ? 0 : h == &interfaceMark[1] ? 1 : -1; }
const char* const interfaceIds[] = {"IF0", "IF1"};
const char* const deviceIds[] = {"CAM-A", "CAM-\xFC"};  // zweite ID mit Latin-1-Umlaut

}

/** @endcond */

/// @brief Zugang zur Steuerung, der Test holt sich die Funktion über ihren Namen. @return Die Steuerung
EXPORT Mock* MockGet() { return &mock; }

// Zugang für tests/test_python.py: Python kennt den Aufbau von Mock nicht.

/// @brief Setzt die XML der Kamera ab Adresse 256, davor liegen Register. @param xml Die XML
EXPORT void MockSetXml(const char* xml) {
    mock.setMemory(256, xml);
    char url[64];
    std::snprintf(url, sizeof url, "Local:mock.xml;100;%zx", std::strlen(xml));
    mock.setUrls({url});
}
/**
 * @brief Setzt eine Einstellung.
 * @param name  Name des Felds in Mock
 * @param value Der Wert
 * @return 0 bei unbekanntem Namen, sonst 1
 */
EXPORT int MockSet(const char* name, int value) {
    const std::string n = name;
    if (n == "framesToSend") mock.framesToSend = value;
    else if (n == "chunks") mock.chunks = value != 0;
    else if (n == "eventsToSend") mock.eventsToSend = value;
    else if (n == "fileAccess") mock.fileAccess = value != 0;
    else return 0;
    return 1;
}
/// @brief Offene Systeme, Kameras, Datenströme und Buffer sowie falsche Aufrufe. @return 0, wenn alles aufgeräumt ist
EXPORT int MockOpenCount() { return mock.systems + mock.devices + mock.streams + mock.buffers + mock.misuse; }


/// @cond
// Ab hier die GenTL-Funktionen, Bedeutung siehe GenTL-Standard.
GC GCInitLib() {
    if (mock.initResult) return fail(mock.initResult);
    if (mock.inits != mock.closes) return fail(errResourceInUse);
    ++mock.inits;
    return errSuccess;
}
GC GCCloseLib() {
    if (mock.systems || mock.interfaces || mock.devices) misuse();
    ++mock.closes;
    return errSuccess;
}
GC GCGetLastError(Error* code, char* text, size_t* size) {
    *code = lastCode;
    return deliver("Mock-Text", nullptr, text, size);
}
GC TLGetInfo(Handle h, Cmd cmd, DataType* type, void* buffer, size_t* size) {
    if (h != &systemMark) return misuse();
    if (cmd == tlId) return deliver("Mock\"\xFC\n", type, buffer, size);  // Anführungszeichen, Latin-1, Steuerzeichen
    if (cmd == tlDisplayName) return deliver("Original", type, buffer, size);
    return fail(errNotAvailable);
}
GC TLOpen(Handle* h) {
    if (mock.tlOpenResult) return fail(mock.tlOpenResult);
    if (mock.systems) return fail(errResourceInUse);
    ++mock.systems;
    *h = &systemMark;
    return errSuccess;
}
GC TLClose(Handle h) {
    if (h != &systemMark || mock.interfaces) return misuse();
    --mock.systems;
    return errSuccess;
}
GC TLUpdateInterfaceList(Handle h, Bool8* changed, uint64_t) {
    if (h != &systemMark) return misuse();
    *changed = 0;
    return errSuccess;
}
GC TLGetNumInterfaces(Handle, uint32_t* n) {
    *n = 2;
    return errSuccess;
}
GC TLGetInterfaceID(Handle, uint32_t i, char* id, size_t* size) {
    if (i > 1) return fail(errInvalidIndex);
    return deliver(interfaceIds[i], nullptr, id, size);
}
GC TLOpenInterface(Handle, const char* id, Handle* h) {
    const int i = !std::strcmp(id, "IF0") ? 0 : 1;
    if (mock.allInterfacesBad || mock.badInterface == i) return fail(errAccessDenied);
    ++mock.interfaces;
    *h = &interfaceMark[i];
    return errSuccess;
}
GC IFClose(Handle h) {
    if (interfaceIndex(h) < 0 || mock.devices) return misuse();
    --mock.interfaces;
    return errSuccess;
}
GC IFUpdateDeviceList(Handle h, Bool8* changed, uint64_t) {
    if (interfaceIndex(h) < 0) return misuse();
    *changed = 0;
    return errSuccess;
}
GC IFGetNumDevices(Handle h, uint32_t* n) {
    *n = interfaceIndex(h) == 0 ? 2 : 1;
    return errSuccess;
}
GC IFGetDeviceID(Handle, uint32_t i, char* id, size_t* size) {
    if (i > 1) return fail(errInvalidIndex);
    return deliver(deviceIds[i], nullptr, id, size);
}
GC IFGetDeviceInfo(Handle, const char* id, Cmd cmd, DataType* type, void* buffer, size_t* size) {
    const int32_t status = statusReadWrite;
    switch (cmd) {
    case deviceVendor: return deliver("Mock", type, buffer, size);
    case deviceModel: return deliver(std::string("Modell ") + id, type, buffer, size);
    case deviceSerialNumber: return deliver(std::string(300, '7'), type, buffer, size);  // länger als das Feld
    case deviceAccessStatus: return deliver(typeInt32, &status, sizeof status, type, buffer, size);
    default: return fail(errNotAvailable);
    }
}
GC IFOpenDevice(Handle h, const char* id, int32_t access, Handle* device) {
    if (interfaceIndex(h) < 0) return misuse();
    if (mock.openDeviceResult) return fail(mock.openDeviceResult);
    mock.lastAccess = access;
    std::snprintf(mock.lastDevice, sizeof mock.lastDevice, "%s/%s", interfaceIds[interfaceIndex(h)], id);
    ++mock.devices;
    *device = &deviceMark;
    return errSuccess;
}
GC DevGetPort(Handle h, Handle* port) {
    if (h != &deviceMark) return misuse();
    *port = &portMark;
    return errSuccess;
}
GC DevClose(Handle h) {
    if (h != &deviceMark || mock.streams || mock.deviceEvents) return misuse();
    --mock.devices;
    return errSuccess;
}
GC GCReadPort(Handle h, uint64_t address, void* buffer, size_t* size) {
    if (isModule(h)) {
        if (address + *size > sizeof mock.moduleMemory) return fail(errInvalidAddress);
        std::memcpy(buffer, mock.moduleMemory + address, *size);
        return errSuccess;
    }
    if (h != &portMark) return misuse();
    if (address > mock.memorySize || *size > mock.memorySize - address) return fail(errInvalidAddress);
    if (mock.shortRead) --*size;
    std::memcpy(buffer, mock.memory + address, *size);
    return errSuccess;
}
// Register: 0 Datei, 4 Operation, 8 Ausführen, 12 Modus, 16 Position, 20 Länge, 24 Status, 28 Ergebnis, 32 Größe, 64..127 Puffer
static void fileOperation() {
    const auto reg = [](size_t at) {
        uint32_t v;
        std::memcpy(&v, mock.memory + at, 4);
        return v;
    };
    const auto set = [](size_t at, uint32_t v) { std::memcpy(mock.memory + at, &v, 4); };
    const uint32_t operation = reg(4), position = reg(16), length = reg(20);
    uint32_t result = 0;
    bool ok = true;
    ++mock.fileOperations;
    switch (operation) {
    case 0:  // Open
        ok = !mock.fileOpen;
        if (ok && reg(12) == 1) mock.fileSize = 0;
        mock.fileOpen = mock.fileOpen || ok;
        break;
    case 1:  // Close
        ok = mock.fileOpen && !mock.closeFails;
        mock.fileOpen = false;
        break;
    case 2:  // Read
        ok = mock.fileOpen && length <= 64;
        if (ok && position < mock.fileSize) result = static_cast<uint32_t>(mock.fileSize - position < length ? mock.fileSize - position : length);
        std::memset(mock.memory + 64, 0xEE, 64);
        std::memcpy(mock.memory + 64, mock.file + position, result);
        break;
    case 3: {  // Write
        ok = mock.fileOpen && length <= 64 && reg(12) != 0;
        const auto limit = static_cast<uint32_t>(mock.fileLimit);
        if (ok && position < limit) result = limit - position < length ? limit - position : length;
        std::memcpy(mock.file + position, mock.memory + 64, result);
        if (position + result > mock.fileSize) mock.fileSize = position + result;
        break;
    }
    default:  // Delete
        ok = !mock.fileOpen;
        mock.fileSize = 0;
    }
    set(24, ok ? 0 : 1);
    set(28, result);
    set(32, static_cast<uint32_t>(mock.fileSize));
    set(8, 0);  // fertig
}

GC GCWritePort(Handle h, uint64_t address, const void* buffer, size_t* size) {
    if (isModule(h)) {
        if (address + *size > 16) return fail(errInvalidAddress);
        std::memcpy(mock.moduleMemory + address, buffer, *size);
        ++mock.moduleWrites;
        return errSuccess;
    }
    if (h != &portMark) return misuse();
    if (address > mock.memorySize || *size > mock.memorySize - address) return fail(errInvalidAddress);
    std::memcpy(mock.memory + address, buffer, *size);
    if (mock.fileAccess && address == 8) fileOperation();
    return errSuccess;
}
GC GCGetNumPortURLs(Handle h, uint32_t* n) {
    if (isModule(h)) {
        *n = mock.moduleXmlSize ? 1 : 0;
        return errSuccess;
    }
    if (mock.legacyUrl) return fail(errNotImplemented);
    *n = mock.urlCount;
    return errSuccess;
}
GC GCGetPortURLInfo(Handle h, uint32_t i, Cmd cmd, DataType* type, void* buffer, size_t* size) {
    if (isModule(h)) {
        char url[64];
        std::snprintf(url, sizeof url, "local:module.xml;   10;%zx", mock.moduleXmlSize);
        return deliver(url, type, buffer, size);
    }
    if (cmd != urlUrl || i >= mock.urlCount) return fail(errInvalidParameter);
    return deliver(mock.urls[i], type, buffer, size);
}
GC GCGetPortURL(Handle h, char* url, size_t* size) {
    if (isModule(h) || mock.urlCount == 0) return fail(errNotAvailable);
    return deliver(mock.urls[0], nullptr, url, size);
}

// ---- Datenstrom: Ein Thread füllt Buffer, jedes Byte hängt von der Bildnummer ab. ----

namespace {

struct Buffer {
    std::vector<unsigned char> own;
    unsigned char* data = nullptr;
    size_t size = 0;
    void* user = nullptr;
    uint64_t id = 0;
    enum { idle, input, output } where = idle;
};
int eventMark, cameraEventMark;
std::mutex streamMutex;
std::condition_variable streamChanged;
std::map<Handle, std::unique_ptr<Buffer>> bufferMap;
std::deque<Buffer*> inputPool, outputQueue;
std::thread generator;
bool generating = false;

void generate() {
    std::unique_lock<std::mutex> lock(streamMutex);
    uint64_t id = mock.firstId;
    while (generating) {
        if (mock.framesToSend == 0 || inputPool.empty()) {
            streamChanged.wait_for(lock, std::chrono::milliseconds(1));
            continue;
        }
        if (mock.framesToSend > 0) --mock.framesToSend;
        id += static_cast<uint64_t>(mock.skipIds.exchange(0));
        Buffer* b = inputPool.front();
        inputPool.pop_front();
        b->id = id++;
        std::memset(b->data, static_cast<int>(b->id % 251), b->size);
        if (mock.chunks && b->size >= 56) {
            const unsigned char tail[24] = {0, 0, 0, 1, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0, 0, static_cast<unsigned char>(b->id), 0, 0, 0, 7, 0, 0, 0, 8};
            std::memcpy(b->data + 32, tail, sizeof tail);
        }
        b->where = Buffer::output;
        outputQueue.push_back(b);
        streamChanged.notify_all();
    }
}

Error addBuffer(std::unique_ptr<Buffer> b, void* user, Handle* h) {
    const std::lock_guard<std::mutex> lock(streamMutex);
    b->user = user;
    *h = b.get();
    bufferMap[*h] = std::move(b);
    ++mock.buffers;
    return errSuccess;
}

}

GC DevGetNumDataStreams(Handle, uint32_t* n) {
    *n = 1;
    return errSuccess;
}
GC DevGetDataStreamID(Handle, uint32_t, char* id, size_t* size) { return deliver("Stream0", nullptr, id, size); }
GC DevOpenDataStream(Handle h, const char* id, Handle* stream) {
    if (h != &deviceMark || std::strcmp(id, "Stream0")) return misuse();
    ++mock.streams;
    *stream = &streamMark;
    return errSuccess;
}
GC DSClose(Handle h) {
    if (h != &streamMark || mock.buffers || mock.events || mock.acquiring) return misuse();
    --mock.streams;
    return errSuccess;
}
GC DSGetInfo(Handle, Cmd cmd, DataType* type, void* buffer, size_t* size) {
    const size_t minimum = 3;
    if (cmd == streamBufferAnnounceMin) return deliver(typeSizet, &minimum, sizeof minimum, type, buffer, size);
    return fail(errNotImplemented);
}
GC DSAllocAndAnnounceBuffer(Handle, size_t size, void* user, Handle* h) {
    if (mock.noAlloc) return fail(errNotImplemented);
    auto b = std::make_unique<Buffer>();
    b->own.resize(size);
    b->data = b->own.data();
    b->size = size;
    return addBuffer(std::move(b), user, h);
}
GC DSAnnounceBuffer(Handle, void* memory, size_t size, void* user, Handle* h) {
    auto b = std::make_unique<Buffer>();
    b->data = static_cast<unsigned char*>(memory);
    b->size = size;
    return addBuffer(std::move(b), user, h);
}
GC DSQueueBuffer(Handle, Handle h) {
    const std::lock_guard<std::mutex> lock(streamMutex);
    if (mock.queueResult) return fail(mock.queueResult);
    const auto it = bufferMap.find(h);
    if (it == bufferMap.end() || it->second->where != Buffer::idle) return misuse();
    it->second->where = Buffer::input;
    inputPool.push_back(it->second.get());
    streamChanged.notify_all();
    return errSuccess;
}
GC DSFlushQueue(Handle, int32_t operation) {
    if (operation != flushAllDiscard) return misuse();
    const std::lock_guard<std::mutex> lock(streamMutex);
    for (auto* q : {&inputPool, &outputQueue}) {
        for (Buffer* b : *q) b->where = Buffer::idle;
        q->clear();
    }
    return errSuccess;
}
GC DSRevokeBuffer(Handle, Handle h, void**, void**) {
    const std::lock_guard<std::mutex> lock(streamMutex);
    const auto it = bufferMap.find(h);
    if (it == bufferMap.end() || it->second->where != Buffer::idle) return misuse();
    bufferMap.erase(it);
    --mock.buffers;
    return errSuccess;
}
GC DSStartAcquisition(Handle, int32_t, uint64_t count) {
    if (mock.startResult) return fail(mock.startResult);
    if (count != infinite || mock.buffers < 3 || mock.acquiring) return misuse();
    ++mock.acquiring;
    generating = true;
    generator = std::thread(generate);
    return errSuccess;
}
GC DSStopAcquisition(Handle, int32_t) {
    if (!mock.acquiring) return misuse();
    {
        const std::lock_guard<std::mutex> lock(streamMutex);
        generating = false;
        streamChanged.notify_all();
    }
    generator.join();
    --mock.acquiring;
    return errSuccess;
}
GC DSGetBufferInfo(Handle, Handle h, Cmd cmd, DataType* type, void* value, size_t* size) {
    const std::lock_guard<std::mutex> lock(streamMutex);
    const auto it = bufferMap.find(h);
    if (it == bufferMap.end()) return misuse();
    const Buffer& b = *it->second;
    const void* base = b.data;
    const size_t width = 8, height = 4, filled = size_t{1} << 40;  // unsinniger Wert wie bei echten Producern
    const uint64_t pixelFormat = 0x01080001, space = pixelFormatPfnc32, time = b.id * 1000;
    const Bool8 incomplete = mock.incomplete;
    switch (cmd) {
    case bufferBase: return deliver(typePtr, &base, sizeof base, type, value, size);
    case bufferSize: return deliver(typeSizet, &b.size, sizeof b.size, type, value, size);
    case bufferIsIncomplete: return deliver(typeBool8, &incomplete, sizeof incomplete, type, value, size);
    default: break;
    }
    if (mock.fewInfos) return fail(errNotAvailable);
    switch (cmd) {
    case bufferSizeFilled: return deliver(typeSizet, &filled, sizeof filled, type, value, size);
    case bufferWidth: return deliver(typeSizet, &width, sizeof width, type, value, size);
    case bufferHeight: return deliver(typeSizet, &height, sizeof height, type, value, size);
    case bufferPixelFormat: return deliver(typeUint64, &pixelFormat, sizeof pixelFormat, type, value, size);
    case bufferPixelFormatNamespace: return deliver(typeUint64, &space, sizeof space, type, value, size);
    case bufferFrameId: return deliver(typeUint64, &b.id, sizeof b.id, type, value, size);
    case bufferTimestamp: return deliver(typeUint64, &time, sizeof time, type, value, size);
    default: return fail(errNotAvailable);
    }
}
GC GCRegisterEvent(Handle source, int32_t type, Handle* event) {
    if (source == &deviceMark && type == eventRemoteDevice) {
        ++mock.deviceEvents;
        *event = &cameraEventMark;
        return errSuccess;
    }
    if (source != &streamMark || type != eventNewBuffer) return misuse();
    ++mock.events;
    *event = &eventMark;
    return errSuccess;
}
GC GCUnregisterEvent(Handle source, int32_t type) {
    if (source == &deviceMark && type == eventRemoteDevice) {
        --mock.deviceEvents;
        return errSuccess;
    }
    if (source != &streamMark || type != eventNewBuffer) return misuse();
    --mock.events;
    return errSuccess;
}
GC EventGetInfo(Handle event, Cmd cmd, DataType* type, void* value, size_t* size) {
    const size_t largest = 6;
    if (event != &cameraEventMark || cmd != eventSizeMax) return fail(errNotImplemented);
    return deliver(typeSizet, &largest, sizeof largest, type, value, size);
}
GC EventGetDataInfo(Handle event, const void* data, size_t dataSize, Cmd cmd, DataType* type, void* value, size_t* size) {
    if (event != &cameraEventMark || dataSize != 6) return misuse();
    uint16_t id;
    std::memcpy(&id, data, sizeof id);
    const uint64_t number = id;
    char text[16];
    std::snprintf(text, sizeof text, "%04X", id);
    switch (cmd) {
    case eventDataId: return deliver(text, type, value, size);
    case eventDataValue: return deliver(typeBuffer, data, dataSize, type, value, size);
    case eventDataNumericId: return mock.eventIdAsText ? fail(errNotImplemented) : deliver(typeUint64, &number, sizeof number, type, value, size);
    default: return fail(errNotImplemented);
    }
}
GC DSGetBufferChunkData(Handle, Handle h, ChunkData* chunks, size_t* count) {
    if (mock.noChunkFunction) return fail(errNotImplemented);
    if (!mock.chunks) return fail(errNoData);
    const std::lock_guard<std::mutex> lock(streamMutex);
    if (!bufferMap.count(h)) return misuse();
    const ChunkData list[2] = {{1, 0, 32}, {7, 40, mock.badChunk ? size_t{100} : size_t{8}}};
    if (chunks && *count < 2) return fail(errBufferTooSmall);
    if (chunks) std::memcpy(chunks, list, sizeof list);
    *count = 2;
    return errSuccess;
}
GC EventGetData(Handle event, void* data, size_t* size, uint64_t timeout) {
    if (event == &cameraEventMark) {
        for (uint64_t waited = 0; mock.eventsToSend == 0; ++waited) {
            if (waited >= timeout) return fail(errTimeout);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        const int left = --mock.eventsToSend;
        if (*size < 6) return fail(errBufferTooSmall);
        const auto id = static_cast<uint16_t>(mock.eventId);
        const int32_t counter = 100 + left;
        std::memcpy(data, &id, 2);
        std::memcpy(static_cast<char*>(data) + 2, &counter, 4);
        *size = 6;
        return errSuccess;
    }
    if (event != &eventMark || *size < sizeof(NewBufferData)) return misuse();
    std::unique_lock<std::mutex> lock(streamMutex);
    if (!streamChanged.wait_for(lock, std::chrono::milliseconds(timeout), [] { return !outputQueue.empty(); })) return fail(errTimeout);
    Buffer* b = outputQueue.front();
    outputQueue.pop_front();
    b->where = Buffer::idle;
    const NewBufferData result{b, b->user};
    std::memcpy(data, &result, sizeof result);
    *size = sizeof result;
    return errSuccess;
}
/// @endcond
