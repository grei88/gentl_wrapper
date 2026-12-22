/**
 * @file test_api.cpp
 * @brief Testet die C-API gegen den Mock-Producer.
 */
#include "check.h"
#include "gentl_abi.h"
#include "gentl_wrapper.h"
#include "mock_producer.h"

#include <chrono>
#include <cstring>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {

Mock* loadMock(const char* file) {
#ifdef _WIN32
    const HMODULE h = LoadLibraryA(file);
    const auto get = h ? reinterpret_cast<Mock* (*)()>(reinterpret_cast<void*>(GetProcAddress(h, "MockGet"))) : nullptr;
#else
    void* h = dlopen(file, RTLD_NOW | RTLD_LOCAL);
    const auto get = h ? reinterpret_cast<Mock* (*)()>(dlsym(h, "MockGet")) : nullptr;
#endif
    return get ? get() : nullptr;
}

const std::string xml = "<RegisterDescription></RegisterDescription>";

bool errorHas(const char* text) { return std::strstr(gtw_last_error(), text) != nullptr; }

void testErrors(const char* cti, Mock& mock) {
    gtw_system* system = reinterpret_cast<gtw_system*>(1);
    CHECK(gtw_system_open(nullptr, &system) == GTW_ERR_INVALID_ARGUMENT && !system);
    CHECK(gtw_system_open(cti, nullptr) == GTW_ERR_INVALID_ARGUMENT);
    CHECK(gtw_system_open("gibt/es/nicht.cti", &system) == GTW_ERR_NOT_FOUND && !system);
    CHECK(errorHas("nicht.cti"));
#ifdef _WIN32
    CHECK(gtw_system_open("C:/Windows/System32/version.dll", &system) == GTW_ERR_LOAD);
    CHECK(errorHas("GCInitLib"));
#endif
    mock.initResult = gtwlib::gentl::errResourceInUse;
    CHECK(gtw_system_open(cti, &system) == GTW_ERR_BUSY);
    mock.initResult = 0;
    mock.tlOpenResult = gtwlib::gentl::errIo;
    CHECK(gtw_system_open(cti, &system) == GTW_ERR_IO);
    CHECK(errorHas("TLOpen: GC_ERR_IO (-1010): Mock-Text"));
    mock.tlOpenResult = 0;
    CHECK(mock.inits == mock.closes);
    gtw_system_close(nullptr);
    gtw_camera_close(nullptr);
    CHECK(gtw_read(nullptr, 0, &system, 1) == GTW_ERR_INVALID_ARGUMENT);
}

void testCameras(const char* cti, Mock& mock) {
    gtw_system *a = nullptr, *b = nullptr;
    const int inits = mock.inits;
    CHECK(gtw_system_open(cti, &a) == GTW_OK);
    CHECK(gtw_system_open(cti, &b) == GTW_OK);
    CHECK(mock.inits == inits + 1);  // gemeinsam genutzt
    gtw_system_close(b);
    CHECK(mock.systems == 1);
    gtw_system_info sys{};
    CHECK(gtw_system_get_info(a, &sys) == GTW_ERR_INVALID_ARGUMENT);
    sys.struct_size = sizeof sys;
    CHECK(gtw_system_get_info(a, &sys) == GTW_OK && !std::strcmp(sys.id, "Mock\"\xC3\xBC\n") && !std::strcmp(sys.display_name, "Original") && sys.model[0] == 0);

    gtw_camera* camera = nullptr;
    CHECK(gtw_camera_open(a, nullptr, "CAM-A", GTW_ACCESS_CONTROL, &camera) == GTW_ERR_NOT_FOUND);

    size_t count = 0;
    CHECK(gtw_system_refresh(a, 10, &count) == GTW_OK && count == 3);
    CHECK(gtw_system_refresh(a, 10, nullptr) == GTW_OK);
    CHECK(mock.interfaces == 2);  // nicht doppelt geöffnet

    gtw_camera_info info{};
    CHECK(gtw_system_camera_info(a, 1, &info) == GTW_ERR_INVALID_ARGUMENT);
    info.struct_size = sizeof info;
    CHECK(gtw_system_camera_info(a, 3, &info) == GTW_ERR_NOT_FOUND);
    CHECK(gtw_system_camera_info(a, 1, &info) == GTW_OK);
    CHECK(!std::strcmp(info.id, "CAM-\xC3\xBC") && !std::strcmp(info.interface_id, "IF0") && !std::strcmp(info.vendor, "Mock"));
    CHECK(std::strlen(info.serial) == sizeof info.serial - 1 && info.version[0] == 0);
    CHECK(info.access_status == GTW_STATUS_READ_WRITE);

    // Ein Programm mit neuerem, größerem Struct: Der unbekannte Teil bleibt unberührt.
    struct {
        gtw_camera_info info;
        unsigned char tail[16];
    } larger;
    std::memset(&larger, 0xAA, sizeof larger);
    larger.info.struct_size = sizeof larger;
    CHECK(gtw_system_camera_info(a, 0, &larger.info) == GTW_OK && larger.tail[0] == 0xAA && larger.info.struct_size == sizeof larger);

    // Die ID geht im Original an den Producer zurück, nicht als UTF-8.
    CHECK(gtw_camera_open(a, nullptr, info.id, GTW_ACCESS_READ_ONLY, &camera) == GTW_OK);
    CHECK(!std::strcmp(mock.lastDevice, "IF0/CAM-\xFC") && mock.lastAccess == gtwlib::gentl::accessReadOnly);
    gtw_camera_close(camera);
    CHECK(mock.devices == 0);
    CHECK(gtw_camera_open(a, "IF1", "CAM-A", GTW_ACCESS_EXCLUSIVE, &camera) == GTW_OK);
    CHECK(!std::strcmp(mock.lastDevice, "IF1/CAM-A") && mock.lastAccess == gtwlib::gentl::accessExclusive);
    gtw_camera_close(camera);
    CHECK(gtw_camera_open(a, nullptr, "CAM-A", 99, &camera) == GTW_ERR_INVALID_ARGUMENT && !camera);
    mock.openDeviceResult = gtwlib::gentl::errAccessDenied;
    CHECK(gtw_camera_open(a, nullptr, "CAM-A", GTW_ACCESS_CONTROL, &camera) == GTW_ERR_ACCESS_DENIED);
    mock.openDeviceResult = 0;

    // Die Kamera überlebt ihr System.
    mock.setMemory(256, "");
    CHECK(gtw_camera_open(a, nullptr, "CAM-A", GTW_ACCESS_CONTROL, &camera) == GTW_OK);
    gtw_system_close(a);
    CHECK(mock.systems == 1);
    const uint32_t out = 0x12345678;
    uint32_t in = 0;
    CHECK(gtw_write(camera, 8, &out, sizeof out) == GTW_OK);
    CHECK(gtw_read(camera, 8, &in, sizeof in) == GTW_OK && in == out);
    CHECK(gtw_read(camera, 254, &in, sizeof in) == GTW_ERR_INVALID_VALUE);
    CHECK(gtw_read(camera, 0, &in, 0) == GTW_ERR_INVALID_ARGUMENT);
    mock.shortRead = true;
    CHECK(gtw_read(camera, 8, &in, sizeof in) == GTW_ERR_IO);
    mock.shortRead = false;

    // Die XML steht erst hinter der zweiten URL.
    mock.setMemory(0, xml);
    size_t size = 0;
    mock.setUrls({"File:unavailable.xml"});
    CHECK(gtw_camera_xml(camera, nullptr, &size) == GTW_ERR_NOT_FOUND);
    char url[64];
    std::snprintf(url, sizeof url, "Local:mock.xml;0;%zx", xml.size());
    mock.setUrls({"File:unavailable.xml", url});
    CHECK(gtw_camera_xml(camera, nullptr, &size) == GTW_OK && size == xml.size() + 1);
    std::string text(size, '?');
    size_t tooSmall = size - 1;
    CHECK(gtw_camera_xml(camera, text.data(), &tooSmall) == GTW_ERR_BUFFER_TOO_SMALL && tooSmall == size && text[0] == '?');
    CHECK(gtw_camera_xml(camera, text.data(), &size) == GTW_OK && xml == text.c_str());
    gtw_camera_close(camera);
    CHECK(mock.systems == 0 && mock.interfaces == 0 && mock.devices == 0 && mock.inits == mock.closes);

    // Producer, der nur GCGetPortURL kennt
    mock.legacyUrl = true;
    mock.setUrls({url});
    CHECK(gtw_system_open(cti, &a) == GTW_OK && gtw_system_refresh(a, 10, nullptr) == GTW_OK);
    CHECK(gtw_camera_open(a, nullptr, "CAM-A", GTW_ACCESS_READ_ONLY, &camera) == GTW_OK);
    CHECK(gtw_camera_xml(camera, nullptr, &size) == GTW_OK && size == xml.size() + 1);
    gtw_camera_close(camera);
    gtw_system_close(a);
    mock.legacyUrl = false;
}

// Ein Durchgang durch alle Feature-Funktionen. Die Auswertung selbst prüft test_nodemap.
void testFeatures(const char* cti, Mock& mock) {
    const std::string features =
        "<RegisterDescription><Category Name=\"Root\"><pFeature>Image</pFeature></Category><Category Name=\"Image\"><pFeature>Width</pFeature><pFeature>Gain</pFeature>"
        "<pFeature>Mode</pFeature><pFeature>Flip</pFeature><pFeature>Go</pFeature><pFeature>Alien</pFeature></Category>"
        "<IntReg Name=\"Width\"><Description>Breite</Description><Unit>px</Unit><Address>0</Address><Length>4</Length><AccessMode>RW</AccessMode><pPort>Device</pPort></IntReg>"
        "<Float Name=\"Gain\"><Value>1.5</Value><Min>0</Min><Max>10</Max></Float>"
        "<Enumeration Name=\"Mode\"><EnumEntry Name=\"Off\"><Value>0</Value></EnumEntry><EnumEntry Name=\"On\"><DisplayName>An</DisplayName><Value>1</Value></EnumEntry><Value>0</Value></Enumeration>"
        "<Boolean Name=\"Flip\"><Value>0</Value></Boolean><Command Name=\"Go\"><pValue>GoReg</pValue><CommandValue>1</CommandValue></Command>"
        "<IntReg Name=\"GoReg\"><Address>4</Address><Length>4</Length><AccessMode>RW</AccessMode><pPort>Device</pPort></IntReg>"
        "<Fremd Name=\"Alien\"/><Port Name=\"Device\"/></RegisterDescription>";
    mock.setMemory(16, features);
    char url[64];
    std::snprintf(url, sizeof url, "Local:mock.xml;10;%zx", features.size());
    mock.setUrls({url});

    gtw_system* system = nullptr;
    gtw_camera* camera = nullptr;
    CHECK(gtw_system_open(cti, &system) == GTW_OK && gtw_system_refresh(system, 10, nullptr) == GTW_OK);
    CHECK(gtw_camera_open(system, nullptr, "CAM-A", GTW_ACCESS_CONTROL, &camera) == GTW_OK);

    size_t count = 0;
    CHECK(gtw_feature_count(camera, &count) == GTW_OK && count == 6);
    gtw_feature f{};
    CHECK(gtw_feature_by_index(camera, 0, &f) == GTW_ERR_INVALID_ARGUMENT);
    f.struct_size = sizeof f;
    CHECK(gtw_feature_by_index(camera, 6, &f) == GTW_ERR_NOT_FOUND);
    CHECK(gtw_feature_by_index(camera, 0, &f) == GTW_OK);
    CHECK(!std::strcmp(f.name, "Width") && !std::strcmp(f.display_name, "Width") && !std::strcmp(f.category, "Image") && !std::strcmp(f.unit, "px"));
    CHECK(!std::strcmp(f.description, "Breite") && f.type == GTW_TYPE_INT && f.access == GTW_FEATURE_READ_WRITE && f.has_range && f.int_max == 0xFFFFFFFFll);
    CHECK(gtw_feature_by_name(camera, "Gain", &f) == GTW_OK && f.type == GTW_TYPE_FLOAT && f.float_max == 10);
    CHECK(gtw_feature_by_name(camera, "Alien", &f) == GTW_OK && f.type == GTW_TYPE_UNKNOWN && f.access == GTW_FEATURE_NOT_IMPLEMENTED);
    CHECK(gtw_feature_by_name(camera, "Mode", &f) == GTW_OK && f.type == GTW_TYPE_ENUM && f.entry_count == 2);
    gtw_enum_entry e{};
    e.struct_size = sizeof e;
    CHECK(gtw_enum_entry_at(camera, "Mode", 1, &e) == GTW_OK && !std::strcmp(e.name, "On") && !std::strcmp(e.display_name, "An") && e.value == 1 && e.is_available);
    CHECK(gtw_enum_entry_at(camera, "Mode", 2, &e) == GTW_ERR_NOT_FOUND && gtw_enum_entry_at(camera, "Width", 0, &e) == GTW_ERR_WRONG_TYPE);

    gtw_category c{};
    CHECK(gtw_category_count(camera, GTW_MODULE_CAMERA, &count) == GTW_OK && count == 1 && gtw_category_by_index(camera, 0, 0, &c) == GTW_ERR_INVALID_ARGUMENT);
    c.struct_size = sizeof c;
    CHECK(gtw_category_by_index(camera, GTW_MODULE_CAMERA, 0, &c) == GTW_OK && !std::strcmp(c.name, "Image") && !std::strcmp(c.display_name, "Image") && !*c.parent);
    CHECK(gtw_category_by_index(camera, GTW_MODULE_CAMERA, 1, &c) == GTW_ERR_NOT_FOUND && gtw_category_count(camera, 5, &count) == GTW_ERR_INVALID_ARGUMENT);
    CHECK(gtw_selected_count(camera, "Width", &count) == GTW_OK && count == 0 && gtw_selected_count(camera, "Nix", &count) == GTW_ERR_NOT_FOUND);

    int64_t i = 0;
    double d = 0;
    int32_t b = -1;
    CHECK(gtw_set_int(camera, "Width", 640) == GTW_OK && gtw_get_int(camera, "Width", &i) == GTW_OK && i == 640 && mock.memory[0] == 0x80);
    CHECK(gtw_set_float(camera, "Gain", 2.5) == GTW_OK && gtw_get_float(camera, "Gain", &d) == GTW_OK && d == 2.5);
    CHECK(gtw_set_float(camera, "Gain", 11) == GTW_ERR_INVALID_VALUE && errorHas("11 is not between 0 and 10"));
    CHECK(gtw_set_bool(camera, "Flip", 7) == GTW_OK && gtw_get_bool(camera, "Flip", &b) == GTW_OK && b == 1);
    CHECK(gtw_set_string(camera, "Mode", "On") == GTW_OK);
    char text[8];
    size_t size = 2;
    CHECK(gtw_get_string(camera, "Mode", text, &size) == GTW_ERR_BUFFER_TOO_SMALL && size == 3);
    CHECK(gtw_get_string(camera, "Mode", text, &size) == GTW_OK && !std::strcmp(text, "On"));
    // Features vertragen kürzere Antworten, der Rest gilt als null (SVS-Producer bei Texten).
    mock.shortRead = true;
    CHECK(gtw_get_int(camera, "Width", &i) == GTW_OK && i == 640);
    mock.shortRead = false;
    unsigned char raw[4];
    size = 0;
    CHECK(gtw_get_data(camera, "Width", nullptr, &size) == GTW_OK && size == 4);
    CHECK(gtw_get_data(camera, "Width", raw, &size) == GTW_OK && raw[1] == 2);
    raw[1] = 3;
    CHECK(gtw_set_data(camera, "Width", raw, 2) == GTW_OK && gtw_get_int(camera, "Width", &i) == GTW_OK && i == 0x380);
    CHECK(gtw_get_int(camera, "Nix", &i) == GTW_ERR_NOT_FOUND && gtw_get_int(camera, "Gain", &i) == GTW_ERR_WRONG_TYPE);
    CHECK(gtw_get_int(camera, nullptr, &i) == GTW_ERR_INVALID_ARGUMENT && gtw_get_int(camera, "Width", nullptr) == GTW_ERR_INVALID_ARGUMENT);

    // Cache: hält Werte, jeder Weg zum Schreiben verwirft sie, gtw_read geht immer an die Kamera
    CHECK(gtw_set_cache(nullptr, 1) == GTW_ERR_INVALID_ARGUMENT && gtw_set_cache(camera, GTW_INFINITE) == GTW_OK);
    CHECK(gtw_set_int(camera, "Width", 1) == GTW_OK && gtw_get_int(camera, "Width", &i) == GTW_OK && i == 1);
    mock.memory[0] = 2;
    CHECK(gtw_get_int(camera, "Width", &i) == GTW_OK && i == 1);
    CHECK(gtw_read(camera, 0, raw, 4) == GTW_OK && raw[0] == 2);
    raw[0] = 3;
    CHECK(gtw_write(camera, 0, raw, 4) == GTW_OK && gtw_get_int(camera, "Width", &i) == GTW_OK && i == 3);
    mock.memory[0] = 4;
    CHECK(gtw_execute(camera, "Go", 0) == GTW_OK && gtw_get_int(camera, "Width", &i) == GTW_OK && i == 4);
    mock.memory[0] = 5;
    CHECK(gtw_set_cache(camera, GTW_INFINITE) == GTW_OK && gtw_get_int(camera, "Width", &i) == GTW_OK && i == 5);
    CHECK(gtw_set_cache(camera, 0) == GTW_OK);

    // Die Mock-Kamera setzt das Register nie zurück.
    CHECK(gtw_execute(camera, "Go", 0) == GTW_OK && mock.memory[4] == 1);
    CHECK(gtw_execute(camera, "Go", 20) == GTW_ERR_TIMEOUT);
    CHECK(gtw_execute(camera, "Width", 0) == GTW_ERR_WRONG_TYPE);
    gtw_camera_close(camera);

    CHECK(gtw_camera_open(system, nullptr, "CAM-A", GTW_ACCESS_READ_ONLY, &camera) == GTW_OK);
    CHECK(gtw_set_int(camera, "Width", 1) == GTW_ERR_ACCESS_DENIED && gtw_get_int(camera, "Width", &i) == GTW_OK);
    gtw_camera_close(camera);
    gtw_system_close(system);
}

// Bilder: Inhalt, Lücken, Ausleihen, Abbruch, Fehlerwege
void testFrames(const char* cti, Mock& mock) {
    const std::string features =
        "<RegisterDescription><Integer Name=\"PayloadSize\"><Value>32</Value></Integer><Integer Name=\"TLParamsLocked\"><Value>0</Value><Min>0</Min><Max>1</Max></Integer>"
        "<Integer Name=\"Width\"><pValue>WidthReg</pValue></Integer><IntReg Name=\"WidthReg\"><pIsLocked>TLParamsLocked</pIsLocked><Address>8</Address><Length>4</Length><AccessMode>RW</AccessMode><pPort>Device</pPort></IntReg>"
        "<Integer Name=\"Height\"><Value>4</Value></Integer><Enumeration Name=\"PixelFormat\"><EnumEntry Name=\"Mono8\"><Value>0x01080001</Value></EnumEntry><Value>0x01080001</Value></Enumeration>"
        "<Command Name=\"AcquisitionStart\"><pValue>Run</pValue><CommandValue>1</CommandValue></Command><Command Name=\"AcquisitionStop\"><pValue>Run</pValue><CommandValue>0</CommandValue></Command>"
        "<IntReg Name=\"Run\"><Address>0</Address><Length>4</Length><AccessMode>RW</AccessMode><pPort>Device</pPort></IntReg><Port Name=\"Device\"/></RegisterDescription>";
    mock.setMemory(16, features);
    mock.memory[8] = 8;
    char url[64];
    std::snprintf(url, sizeof url, "Local:mock.xml;10;%zx", features.size());
    mock.setUrls({url});

    gtw_system* system = nullptr;
    gtw_camera* camera = nullptr;
    gtw_frame* frame = nullptr;
    gtw_frame_info info{};
    info.struct_size = sizeof info;
    CHECK(gtw_system_open(cti, &system) == GTW_OK && gtw_system_refresh(system, 10, nullptr) == GTW_OK);
    CHECK(gtw_camera_open(system, nullptr, "CAM-A", GTW_ACCESS_CONTROL, &camera) == GTW_OK);
    gtw_system_close(system);

    CHECK(gtw_wait_frame(camera, 0, &frame) == GTW_ERR_NOT_RUNNING && !frame);
    CHECK(gtw_stop(camera) == GTW_OK && gtw_cancel_wait(camera) == GTW_OK);
    gtw_frame_release(nullptr);

    // Inhalt und Angaben, einmal mit Speicher des Producers und einmal mit eigenem
    for (const bool own : {false, true}) {
        mock.noAlloc = own;
        mock.framesToSend = 20;
        CHECK(gtw_start(camera, 4) == GTW_OK && mock.buffers == 4 && mock.memory[0] == 1);
        CHECK(gtw_start(camera, 4) == GTW_ERR_BUSY);
        CHECK(gtw_set_int(camera, "Width", 16) == GTW_ERR_ACCESS_DENIED);  // gesperrt
        for (uint64_t i = 1; i <= 20; ++i) {
            CHECK(gtw_wait_frame(camera, 5000, &frame) == GTW_OK);
            if (!frame) break;
            CHECK(gtw_frame_get_info(frame, &info) == GTW_OK);
            CHECK(info.frame_id == i && info.has_frame_id && info.lost_frames == 0 && info.timestamp == i * 1000 && !info.is_incomplete);
            CHECK(info.size == 32 && info.width == 8 && info.height == 4 && info.stride == 8 && info.pixel_format == 0x01080001);
            const auto* bytes = static_cast<const unsigned char*>(info.data);
            CHECK(bytes && bytes[0] == i % 251 && bytes[31] == i % 251);
            CHECK(!own || reinterpret_cast<uintptr_t>(bytes) % 4096 == 0);
            gtw_frame_release(frame);
        }
        CHECK(gtw_wait_frame(camera, 10, &frame) == GTW_ERR_TIMEOUT && !frame);
        CHECK(gtw_stop(camera) == GTW_OK && mock.buffers == 0 && mock.memory[0] == 0);
        CHECK(gtw_set_int(camera, "Width", 8) == GTW_OK);  // wieder frei
    }
    mock.noAlloc = false;

    // Alle Buffer ausgeliehen, doppelte Rückgabe, Stop mit ausgeliehenen Bildern, Mindestzahl des Producers
    mock.framesToSend = -1;
    CHECK(gtw_start(camera, 1) == GTW_OK && mock.buffers == 3);
    gtw_frame* held[3] = {};
    for (auto& h : held) CHECK(gtw_wait_frame(camera, 5000, &h) == GTW_OK);
    CHECK(held[0] != held[1] && held[1] != held[2] && held[0] != held[2]);
    CHECK(gtw_wait_frame(camera, 20, &frame) == GTW_ERR_TIMEOUT);
    CHECK(gtw_stop(camera) == GTW_ERR_BUSY && mock.acquiring == 1);
    gtw_frame_release(held[0]);
    gtw_frame_release(held[0]);
    CHECK(gtw_wait_frame(camera, 5000, &held[0]) == GTW_OK);
    for (auto* h : held) gtw_frame_release(h);
    CHECK(gtw_stop(camera) == GTW_OK && gtw_stop(camera) == GTW_OK);

    // Lücken, auch über den Überlauf des 16-Bit-Zählers, und unvollständige Bilder
    mock.firstId = 0xFFFE;
    mock.framesToSend = 1;
    mock.incomplete = true;
    CHECK(gtw_start(camera, 3) == GTW_OK);
    CHECK(gtw_wait_frame(camera, 5000, &frame) == GTW_OK && gtw_frame_get_info(frame, &info) == GTW_OK && info.lost_frames == 0 && info.is_incomplete);
    gtw_frame_release(frame);
    mock.skipIds = 5;
    mock.framesToSend = 1;
    CHECK(gtw_wait_frame(camera, 5000, &frame) == GTW_OK && gtw_frame_get_info(frame, &info) == GTW_OK && info.lost_frames == 5);
    gtw_frame_release(frame);
    CHECK(gtw_stop(camera) == GTW_OK);
    mock.incomplete = false;
    mock.firstId = 1;

    // Producer mit wenigen Angaben: Werte kommen aus den Features
    mock.fewInfos = true;
    mock.framesToSend = 1;
    CHECK(gtw_start(camera, 0) == GTW_OK && mock.buffers == 8);
    CHECK(gtw_wait_frame(camera, 5000, &frame) == GTW_OK && gtw_frame_get_info(frame, &info) == GTW_OK);
    CHECK(info.width == 8 && info.height == 4 && info.pixel_format == 0x01080001 && info.size == 32 && !info.has_frame_id);
    gtw_frame_release(frame);
    mock.fewInfos = false;

    // Abbruch und Stop aus einem anderen Thread
    const auto waiter = [&](gtw_status& result) {
        return std::thread([&] {
            gtw_frame* f = nullptr;
            result = gtw_wait_frame(camera, GTW_INFINITE, &f);
        });
    };
    gtw_status result = GTW_OK;
    auto thread = waiter(result);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(gtw_cancel_wait(camera) == GTW_OK);
    thread.join();
    CHECK(result == GTW_ERR_ABORTED && gtw_wait_frame(camera, 0, &frame) == GTW_ERR_TIMEOUT);
    thread = waiter(result);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(gtw_stop(camera) == GTW_OK);
    thread.join();
    CHECK(result == GTW_ERR_ABORTED);

    // Fehler beim Start räumt vollständig auf
    mock.startResult = gtwlib::gentl::errIo;
    CHECK(gtw_start(camera, 4) == GTW_ERR_IO && mock.buffers == 0 && gtw_set_int(camera, "Width", 8) == GTW_OK);
    mock.startResult = 0;

    // Scheitert die Rückgabe eines Bilds, meldet es der nächste Aufruf
    mock.framesToSend = 1;
    CHECK(gtw_start(camera, 4) == GTW_OK && gtw_wait_frame(camera, 5000, &frame) == GTW_OK);
    mock.queueResult = gtwlib::gentl::errIo;
    gtw_frame_release(frame);
    CHECK(gtw_wait_frame(camera, 10, &frame) == GTW_ERR_PRODUCER && errorHas("DSQueueBuffer"));
    mock.queueResult = 0;
    CHECK(gtw_stop(camera) == GTW_OK);

    // Viele Starts, drei Abnehmer gleichzeitig: jedes Bild genau einmal
    for (int round = 0; round < 50; ++round) {
        mock.framesToSend = 30;
        std::atomic<int> received{0};
        std::atomic<uint64_t> sum{0}, lost{0};
        CHECK(gtw_start(camera, 5) == GTW_OK);
        std::vector<std::thread> threads;
        for (int t = 0; t < 3; ++t)
            threads.emplace_back([&] {
                while (received < 30) {
                    gtw_frame* f = nullptr;
                    if (gtw_wait_frame(camera, 1, &f) != GTW_OK) continue;
                    gtw_frame_info fi{};
                    fi.struct_size = sizeof fi;
                    gtw_frame_get_info(f, &fi);
                    sum += fi.frame_id;
                    lost += fi.lost_frames;
                    ++received;
                    gtw_frame_release(f);
                }
            });
        for (auto& t : threads) t.join();
        CHECK(received == 30 && sum == 465 && lost == 0);
        CHECK(gtw_stop(camera) == GTW_OK);
    }

    // Schließen während der Aufnahme, sogar mit ausgeliehenem Bild
    mock.framesToSend = -1;
    CHECK(gtw_start(camera, 4) == GTW_OK && gtw_wait_frame(camera, 5000, &frame) == GTW_OK);
    gtw_camera_close(camera);
    CHECK(mock.buffers == 0 && mock.streams == 0 && mock.events == 0 && mock.devices == 0 && mock.memory[0] == 0);
    mock.framesToSend = 0;
}

// Features auf der PC-Seite und das Anpassen der Paketgröße vor dem ersten Start
void testModules(const char* cti, Mock& mock) {
    const std::string camera_xml =
        "<RegisterDescription><Category Name=\"Root\"><pFeature>GevSCPSPacketSize</pFeature></Category><Integer Name=\"GevSCPSPacketSize\"><Value>576</Value></Integer>"
        "<Integer Name=\"PayloadSize\"><Value>32</Value></Integer><Command Name=\"AcquisitionStart\"><pValue>Run</pValue><CommandValue>1</CommandValue></Command>"
        "<Command Name=\"AcquisitionStop\"><pValue>Run</pValue><CommandValue>0</CommandValue></Command><Integer Name=\"Run\"><Value>0</Value></Integer></RegisterDescription>";
    mock.setMemory(0, camera_xml);
    char url[64];
    std::snprintf(url, sizeof url, "Local:mock.xml;0;%zx", camera_xml.size());
    mock.setUrls({url});

    gtw_system* system = nullptr;
    gtw_camera* camera = nullptr;
    CHECK(gtw_system_open(cti, &system) == GTW_OK && gtw_system_refresh(system, 10, nullptr) == GTW_OK);
    const auto open = [&] { CHECK(gtw_camera_open(system, nullptr, "CAM-A", GTW_ACCESS_CONTROL, &camera) == GTW_OK); };

    // Producer ohne Features auf der PC-Seite: Die Aufnahme geht trotzdem.
    size_t count = 0;
    int64_t value = 0;
    mock.moduleXmlSize = 0;
    open();
    CHECK(gtw_module_feature_count(camera, GTW_MODULE_SYSTEM, &count) != GTW_OK);
    CHECK(gtw_start(camera, 0) == GTW_OK && gtw_stop(camera) == GTW_OK);
    gtw_camera_close(camera);

    mock.setModuleXml(
        "<RegisterDescription><Category Name=\"Root\"><pFeature>Level</pFeature><pFeature>GVSPAdjustPacketSize</pFeature></Category>"
        "<IntReg Name=\"Level\"><Address>0</Address><Length>4</Length><AccessMode>RW</AccessMode><pPort>P</pPort><pSelected>Fehlt</pSelected><pSelected>GVSPPacketSize</pSelected></IntReg><Integer Name=\"GVSPPacketSize\"><Value>1</Value></Integer>"
        "<Command Name=\"GVSPAdjustPacketSize\"><pValue>Adjust</pValue><CommandValue>1</CommandValue></Command>"
        "<IntReg Name=\"Adjust\"><Address>4</Address><Length>4</Length><AccessMode>WO</AccessMode><pPort>P</pPort></IntReg><Port Name=\"P\"/></RegisterDescription>");
    open();
    CHECK(mock.streams == 0);
    const char* const names[] = {"GevSCPSPacketSize", "System:Level", "Interface:Level", "Device:Level", "Stream:Level"};
    for (int m = GTW_MODULE_CAMERA; m <= GTW_MODULE_STREAM; ++m) {
        gtw_feature f{};
        f.struct_size = sizeof f;
        CHECK(gtw_module_feature_count(camera, m, &count) == GTW_OK && count == (m ? 2u : 1u));
        CHECK(gtw_module_feature_by_index(camera, m, 0, &f) == GTW_OK && !std::strcmp(f.name, names[m]));
        CHECK(gtw_feature_by_name(camera, f.name, &f) == GTW_OK && !std::strcmp(f.name, names[m]));  // der Name ist wieder verwendbar
    }
    CHECK(mock.streams == 1);
    char selected[64];
    size_t length = 5;
    CHECK(gtw_selected_count(camera, "Stream:Level", &count) == GTW_OK && count == 1);
    CHECK(gtw_selected_by_index(camera, "Stream:Level", 0, selected, &length) == GTW_ERR_BUFFER_TOO_SMALL && length == sizeof "Stream:GVSPPacketSize");
    CHECK(gtw_selected_by_index(camera, "Stream:Level", 0, selected, &length) == GTW_OK && !std::strcmp(selected, "Stream:GVSPPacketSize"));
    CHECK(gtw_selected_by_index(camera, "Stream:Level", 1, selected, &length) == GTW_ERR_NOT_FOUND);
    CHECK(gtw_module_feature_count(camera, 5, &count) == GTW_ERR_INVALID_ARGUMENT);
    CHECK(gtw_set_int(camera, "System:Level", 7) == GTW_OK && gtw_get_int(camera, "Stream:Level", &value) == GTW_OK && value == 7);
    CHECK(gtw_get_int(camera, "Level", &value) == GTW_ERR_NOT_FOUND && gtw_get_int(camera, "Nix:Level", &value) == GTW_ERR_NOT_FOUND);

    // Der Cache gilt für alle Module, auch für einen erst später geöffneten Datenstrom. Ein Schreibzugriff verwirft überall.
    gtw_camera_close(camera);
    open();
    CHECK(gtw_set_cache(camera, GTW_INFINITE) == GTW_OK && mock.streams == 0);
    CHECK(gtw_get_int(camera, "Stream:Level", &value) == GTW_OK && value == 7);
    mock.moduleMemory[0] = 8;
    CHECK(gtw_get_int(camera, "Stream:Level", &value) == GTW_OK && value == 7);
    CHECK(gtw_set_int(camera, "Device:Level", 9) == GTW_OK && gtw_get_int(camera, "Stream:Level", &value) == GTW_OK && value == 9);
    gtw_camera_close(camera);
    open();

    // Einmal je Kamera, nicht bei jedem Start
    mock.moduleWrites = 0;
    CHECK(gtw_start(camera, 0) == GTW_OK && mock.moduleWrites == 1 && mock.moduleMemory[4] == 1 && gtw_stop(camera) == GTW_OK);
    CHECK(gtw_start(camera, 0) == GTW_OK && mock.moduleWrites == 1 && gtw_stop(camera) == GTW_OK);
    gtw_camera_close(camera);

    // Eine selbst gewählte Paketgröße bleibt
    for (const char* name : {"GevSCPSPacketSize", "Stream:GVSPPacketSize"}) {
        open();
        CHECK(gtw_set_int(camera, name, 1400) == GTW_OK);
        CHECK(gtw_start(camera, 0) == GTW_OK && mock.moduleWrites == 1 && gtw_stop(camera) == GTW_OK);
        gtw_camera_close(camera);
    }
    CHECK(gtw_execute(camera = nullptr, "Stream:GVSPAdjustPacketSize", 0) == GTW_ERR_INVALID_ARGUMENT);
    open();
    CHECK(gtw_execute(camera, "Stream:GVSPAdjustPacketSize", 100) == GTW_OK && mock.moduleWrites == 2);
    gtw_camera_close(camera);
    gtw_system_close(system);
    mock.moduleXmlSize = 0;
}

// Gemeinsamer Anfang: Kamera mit dieser XML öffnen. Die Register liegen ab 0, die XML ab 256.
gtw_camera* openWith(const char* cti, Mock& mock, const std::string& nodes) {
    const std::string text = "<RegisterDescription>" + nodes + "<Port Name=\"Device\"/></RegisterDescription>";
    mock.setMemory(256, text);
    char url[64];
    std::snprintf(url, sizeof url, "Local:mock.xml;100;%zx", text.size());
    mock.setUrls({url});
    gtw_system* system = nullptr;
    gtw_camera* camera = nullptr;
    CHECK(gtw_system_open(cti, &system) == GTW_OK && gtw_system_refresh(system, 10, nullptr) == GTW_OK);
    CHECK(gtw_camera_open(system, nullptr, "CAM-A", GTW_ACCESS_CONTROL, &camera) == GTW_OK);
    gtw_system_close(system);
    return camera;
}

void testChunks(const char* cti, Mock& mock) {
    gtw_camera* camera = openWith(cti, mock,
        "<Integer Name=\"PayloadSize\"><Value>56</Value></Integer><Command Name=\"AcquisitionStart\"><pValue>Run</pValue><CommandValue>1</CommandValue></Command>"
        "<Command Name=\"AcquisitionStop\"><pValue>Run</pValue><CommandValue>0</CommandValue></Command><Integer Name=\"Run\"><Value>0</Value></Integer>"
        "<Integer Name=\"ChunkFrameID\"><pValue>IdReg</pValue></Integer><IntReg Name=\"IdReg\"><Address>0</Address><Length>8</Length><pPort>IdPort</pPort><Endianess>BigEndian</Endianess></IntReg>"
        "<MaskedIntReg Name=\"FlagReg\"><Address>-1</Address><Length>1</Length><pPort>IdPort</pPort><Bit>0</Bit></MaskedIntReg><Boolean Name=\"ChunkOdd\"><pValue>FlagReg</pValue></Boolean>"
        "<IntReg Name=\"TooFar\"><Address>4</Address><Length>8</Length><pPort>IdPort</pPort></IntReg><IntReg Name=\"Absent\"><Address>0</Address><Length>4</Length><pPort>OtherPort</pPort></IntReg>"
        "<Float Name=\"ChunkFloat\"><pValue>IdReg</pValue></Float><Port Name=\"IdPort\"><ChunkID>07</ChunkID></Port><Port Name=\"OtherPort\"><ChunkID>A5</ChunkID></Port>");
    gtw_chunk chunk{};
    chunk.struct_size = sizeof chunk;
    int64_t value = 0;
    size_t count = 0;
    for (const bool split : {false, true}) {  // Producer mit und ohne DSGetBufferChunkData
        mock.chunks = true;
        mock.noChunkFunction = split;
        mock.framesToSend = 2;
        gtw_frame *a = nullptr, *b = nullptr;
        CHECK(gtw_start(camera, 4) == GTW_OK && gtw_wait_frame(camera, 5000, &a) == GTW_OK && gtw_wait_frame(camera, 5000, &b) == GTW_OK);
        CHECK(gtw_frame_chunk_count(a, &count) == GTW_OK && count == 2);
        CHECK(gtw_frame_chunk_at(a, 0, &chunk) == GTW_OK && chunk.id == 1 && chunk.size == 32 && static_cast<const unsigned char*>(chunk.data)[31] == 1);
        CHECK(gtw_frame_chunk_at(a, 1, &chunk) == GTW_OK && chunk.id == 7 && chunk.size == 8 && gtw_frame_chunk_at(a, 2, &chunk) == GTW_ERR_NOT_FOUND);
        // Jedes Bild hat seine eigenen Werte, auch im Wechsel
        CHECK(gtw_frame_get_int(b, "ChunkFrameID", &value) == GTW_OK && value == 2);
        CHECK(gtw_frame_get_int(a, "ChunkFrameID", &value) == GTW_OK && value == 1);
        double d = 0;
        int32_t odd = 0;
        char text[8];
        size_t size = sizeof text;
        CHECK(gtw_frame_get_float(b, "ChunkFloat", &d) == GTW_OK && d == 2);
        CHECK(gtw_frame_get_bool(a, "ChunkOdd", &odd) == GTW_OK && odd == 1 && gtw_frame_get_bool(b, "ChunkOdd", &odd) == GTW_OK && odd == 0);  // Adresse vom Ende
        CHECK(gtw_frame_get_string(b, "ChunkFrameID", text, &size) == GTW_OK && !std::strcmp(text, "2"));
        CHECK(gtw_frame_get_int(a, "TooFar", &value) == GTW_ERR_INVALID_DATA && gtw_frame_get_int(a, "Absent", &value) == GTW_ERR_NOT_AVAILABLE);
        CHECK(gtw_frame_get_int(a, "PayloadSize", &value) == GTW_OK && value == 56);
        CHECK(gtw_get_int(camera, "ChunkFrameID", &value) == GTW_ERR_NOT_AVAILABLE);  // ohne Bild keine Werte
        gtw_frame_release(a);
        gtw_frame_release(b);
        CHECK(gtw_stop(camera) == GTW_OK);

        // Bild ohne Chunks
        mock.chunks = false;
        mock.framesToSend = 1;
        CHECK(gtw_start(camera, 4) == GTW_OK && gtw_wait_frame(camera, 5000, &a) == GTW_OK);
        CHECK(gtw_frame_chunk_count(a, &count) == GTW_OK && count == 0 && gtw_frame_get_int(a, "ChunkFrameID", &value) == GTW_ERR_NOT_AVAILABLE);
        gtw_frame_release(a);
        CHECK(gtw_stop(camera) == GTW_OK);
    }
    mock.noChunkFunction = false;
    mock.chunks = mock.badChunk = true;
    mock.framesToSend = 1;
    gtw_frame* frame = nullptr;
    CHECK(gtw_start(camera, 4) == GTW_OK && gtw_wait_frame(camera, 5000, &frame) == GTW_OK);
    CHECK(gtw_frame_chunk_count(frame, &count) == GTW_ERR_INVALID_DATA);
    mock.chunks = mock.badChunk = false;
    CHECK(gtw_frame_chunk_count(nullptr, &count) == GTW_ERR_INVALID_ARGUMENT && gtw_frame_get_int(nullptr, "x", &value) == GTW_ERR_INVALID_ARGUMENT);
    gtw_frame_release(frame);
    gtw_camera_close(camera);
}

void testEvents(const char* cti, Mock& mock) {
    gtw_camera* camera = openWith(cti, mock,
        "<Enumeration Name=\"EventSelector\"><EnumEntry Name=\"FrameStart\"><Value>0x9002</Value></EnumEntry><EnumEntry Name=\"FrameEnd\"><Value>0x9003</Value></EnumEntry><Value>0x9002</Value></Enumeration>"
        "<IntReg Name=\"StartCounter\"><Address>2</Address><Length>4</Length><pPort>P1</pPort></IntReg><Port Name=\"P1\"><EventID>9002</EventID></Port>"
        "<IntReg Name=\"EndCounter\"><Address>2</Address><Length>4</Length><pPort>P2</pPort></IntReg><Port Name=\"P2\"><EventID>9003</EventID></Port>");
    gtw_event event{};
    event.struct_size = sizeof event;
    int64_t value = 0;
    CHECK(gtw_wait_event(camera, 0, &event) == GTW_ERR_NOT_RUNNING && gtw_stop_events(camera) == GTW_OK);
    CHECK(gtw_start_events(camera) == GTW_OK && gtw_start_events(camera) == GTW_OK && mock.deviceEvents == 1);
    CHECK(gtw_get_int(camera, "StartCounter", &value) == GTW_ERR_NOT_AVAILABLE);
    CHECK(gtw_wait_event(camera, 10, &event) == GTW_ERR_TIMEOUT);

    mock.eventsToSend = 2;
    gtw_event small{};
    CHECK(gtw_wait_event(camera, 1000, &small) == GTW_ERR_INVALID_ARGUMENT && mock.eventsToSend == 2);  // kein Event verloren
    CHECK(gtw_wait_event(camera, 1000, &event) == GTW_OK && event.id == 0x9002 && !std::strcmp(event.name, "FrameStart") && event.size == 6 && event.data[0] == 2);
    CHECK(gtw_get_int(camera, "StartCounter", &value) == GTW_OK && value == 101);
    CHECK(gtw_wait_event(camera, 1000, &event) == GTW_OK && gtw_get_int(camera, "StartCounter", &value) == GTW_OK && value == 100);
    CHECK(gtw_set_cache(camera, GTW_INFINITE) == GTW_OK);
    mock.eventId = 0x9003;
    mock.eventIdAsText = true;
    mock.eventsToSend = 3;
    CHECK(gtw_wait_event(camera, 1000, &event) == GTW_OK && event.id == 0x9003 && !std::strcmp(event.name, "FrameEnd"));
    CHECK(gtw_get_int(camera, "EndCounter", &value) == GTW_OK && value == 102 && gtw_get_int(camera, "StartCounter", &value) == GTW_OK && value == 100);
    CHECK(gtw_wait_event(camera, 1000, &event) == GTW_OK && gtw_get_int(camera, "EndCounter", &value) == GTW_OK && value == 101);  // nie aus dem Cache
    mock.eventId = 0x1234;
    CHECK(gtw_wait_event(camera, 1000, &event) == GTW_OK && event.id == 0x1234 && event.name[0] == 0);
    mock.eventIdAsText = false;

    // Ende aus einem anderen Thread, danach neu starten und mit angemeldeten Events schließen
    gtw_status result = GTW_OK;
    std::thread waiter([&] {
        gtw_event e{};
        e.struct_size = sizeof e;
        result = gtw_wait_event(camera, GTW_INFINITE, &e);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(gtw_stop_events(camera) == GTW_OK && mock.deviceEvents == 0);
    waiter.join();
    CHECK(result == GTW_ERR_ABORTED || result == GTW_ERR_NOT_RUNNING);
    CHECK(gtw_start_events(camera) == GTW_OK);
    gtw_camera_close(camera);
    CHECK(mock.deviceEvents == 0);
}

void testFiles(const char* cti, Mock& mock) {
    const auto reg = [](const std::string& tag, const std::string& name, int address, int length, const char* access) {
        return "<" + tag + " Name=\"" + name + "\"><Address>" + std::to_string(address) + "</Address><Length>" + std::to_string(length) + "</Length><AccessMode>" + access +
               "</AccessMode><pPort>Device</pPort></" + tag + ">";
    };
    const auto choice = [](const std::string& name, const std::string& target, std::initializer_list<const char*> entries) {
        std::string s = "<Enumeration Name=\"" + name + "\">";
        int i = 0;
        for (const char* e : entries) s += "<EnumEntry Name=\"" + std::string(e) + "\"><Value>" + std::to_string(i++) + "</Value></EnumEntry>";
        return s + "<pValue>" + target + "</pValue></Enumeration>";
    };
    gtw_camera* camera = openWith(cti, mock,
        reg("IntReg", "R0", 0, 4, "RW") + reg("IntReg", "R4", 4, 4, "RW") + reg("IntReg", "R8", 8, 4, "RW") + reg("IntReg", "R12", 12, 4, "RW") + reg("IntReg", "FileAccessOffset", 16, 4, "RW") +
        reg("IntReg", "FileAccessLength", 20, 4, "RW") + reg("IntReg", "R24", 24, 4, "RO") + reg("IntReg", "FileOperationResult", 28, 4, "RO") + reg("IntReg", "FileSize", 32, 4, "RO") +
        reg("Register", "FileAccessBuffer", 64, 64, "RW") + choice("FileSelector", "R0", {"UserSet1", "LUT"}) + choice("FileOperationSelector", "R4", {"Open", "Close", "Read", "Write", "Delete"}) +
        choice("FileOpenMode", "R12", {"Read", "Write", "ReadWrite"}) + choice("FileOperationStatus", "R24", {"Success", "Failure"}) +
        "<Command Name=\"FileOperationExecute\"><pValue>R8</pValue><CommandValue>1</CommandValue></Command>");
    mock.fileAccess = true;
    gtw_file* file = nullptr;
    size_t done = 0;
    uint64_t size = 0;
    unsigned char out[300], in[400];
    for (size_t i = 0; i < sizeof out; ++i) out[i] = static_cast<unsigned char>(i * 7 + 1);

    CHECK(gtw_file_open(camera, "Nix", GTW_FILE_READ, 1000, &file) == GTW_ERR_INVALID_VALUE && !file && !mock.fileOpen);
    CHECK(gtw_file_open(camera, "LUT", 9, 1000, &file) == GTW_ERR_INVALID_ARGUMENT);

    // Schreiben und lesen über mehrere Blöcke, Länge kein Vielfaches von 4
    CHECK(gtw_file_open(camera, "LUT", GTW_FILE_WRITE, 1000, &file) == GTW_OK && mock.memory[0] == 1);
    CHECK(gtw_file_write(file, 0, out, 131, &done) == GTW_OK && done == 131 && gtw_file_write(file, 131, out + 131, 169, &done) == GTW_OK && done == 169);
    CHECK(gtw_file_size(file, &size) == GTW_OK && size == 300);
    CHECK(gtw_file_close(file) == GTW_OK && !mock.fileOpen && !std::memcmp(mock.file, out, 300));
    CHECK(gtw_set_cache(camera, GTW_INFINITE) == GTW_OK);
    CHECK(gtw_file_open(camera, "LUT", GTW_FILE_READ, 1000, &file) == GTW_OK);
    CHECK(gtw_file_read(file, 0, in, sizeof in, &done) == GTW_OK && done == 300 && !std::memcmp(in, out, 300));  // Dateiende
    CHECK(gtw_file_read(file, 290, in, 5, &done) == GTW_OK && done == 5 && !std::memcmp(in, out + 290, 5));
    CHECK(gtw_file_read(file, 300, in, 5, &done) == GTW_OK && done == 0);
    CHECK(gtw_file_write(file, 0, out, 4, &done) == GTW_ERR_FILE && done == 0 && errorHas("Write") && errorHas("Failure"));
    // Auswahl zwischendurch verstellt: wird vor jeder Operation neu gesetzt
    CHECK(gtw_set_string(camera, "FileSelector", "UserSet1") == GTW_OK && gtw_file_read(file, 0, in, 4, &done) == GTW_OK && mock.memory[0] == 1);
    CHECK(gtw_file_delete(camera, "LUT", 1000) == GTW_ERR_FILE);  // noch offen
    CHECK(gtw_file_close(file) == GTW_OK && gtw_file_close(nullptr) == GTW_OK);

    // Volle Datei: gezählt wird, was angekommen ist
    mock.fileLimit = 100;
    CHECK(gtw_file_open(camera, "LUT", GTW_FILE_WRITE, 1000, &file) == GTW_OK && gtw_file_write(file, 0, out, 300, &done) == GTW_ERR_FILE && done == 100);
    mock.closeFails = true;
    CHECK(gtw_file_close(file) == GTW_ERR_FILE);
    mock.closeFails = false;
    CHECK(gtw_file_delete(camera, "LUT", 1000) == GTW_OK && mock.fileSize == 0);

    // Die Kamera wird nie fertig
    mock.fileAccess = false;
    CHECK(gtw_file_open(camera, "LUT", GTW_FILE_READ, 20, &file) == GTW_ERR_TIMEOUT && !file);
    gtw_camera_close(camera);

    // Kamera ohne Dateizugriff
    camera = openWith(cti, mock, "");
    CHECK(gtw_file_open(camera, "LUT", GTW_FILE_READ, 20, &file) == GTW_ERR_NOT_FOUND);
    gtw_camera_close(camera);
}

void testBadInterfaces(const char* cti, Mock& mock) {
    gtw_system* system = nullptr;
    size_t count = 0;
    mock.badInterface = 0;
    CHECK(gtw_system_open(cti, &system) == GTW_OK);
    CHECK(gtw_system_refresh(system, 10, &count) == GTW_OK && count == 1);
    gtw_system_close(system);
    mock.badInterface = -1;
    mock.allInterfacesBad = true;
    CHECK(gtw_system_open(cti, &system) == GTW_OK);
    CHECK(gtw_system_refresh(system, 10, &count) == GTW_ERR_ACCESS_DENIED && count == 0);
    gtw_system_close(system);
    mock.allInterfacesBad = false;
}

// Gleichzeitiges Öffnen und Schließen darf nie "belegt" melden.
void testThreads(const char* cti) {
    std::atomic<int> bad{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 300; ++i) {
                gtw_system* system = nullptr;
                size_t count = 0;
                if (gtw_system_open(cti, &system) != GTW_OK || gtw_system_refresh(system, 1, &count) != GTW_OK || count != 3) ++bad;
                gtw_system_close(system);
            }
        });
    for (auto& t : threads) t.join();
    CHECK(bad == 0);
}

}

/**
 * @brief Führt alle Tests aus.
 * @param argc Zahl der Argumente
 * @param argv Pfad des Mock-Producers in argv[1]
 * @return 0 bei Erfolg, 1 bei Fehlern
 */
int main(int argc, char** argv) {
    Mock* mock = argc > 1 ? loadMock(argv[1]) : nullptr;
    if (!mock) {
        std::puts("Mock-Producer nicht geladen");
        return 2;
    }
    CHECK(gtw_version() == 0x010802);
    testErrors(argv[1], *mock);
    testCameras(argv[1], *mock);
    testFeatures(argv[1], *mock);
    testFrames(argv[1], *mock);
    testModules(argv[1], *mock);
    testChunks(argv[1], *mock);
    testEvents(argv[1], *mock);
    testFiles(argv[1], *mock);
    testBadInterfaces(argv[1], *mock);
    testThreads(argv[1]);
    CHECK(mock->misuse == 0 && mock->inits == mock->closes);
    return failures ? 1 : 0;
}
