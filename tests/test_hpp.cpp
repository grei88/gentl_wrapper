/**
 * @file test_hpp.cpp
 * @brief Testet gtw.hpp gegen den Mock-Producer. Der Mock liegt allein in seinem Verzeichnis, das als GENICAM_GENTL64_PATH dient.
 */
#include "check.h"
#include "gtw.hpp"
#include "mock_producer.h"

#include <filesystem>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {

Mock* loadMock(const std::string& file) {
#ifdef _WIN32
    const HMODULE h = LoadLibraryA(file.c_str());
    const auto get = h ? reinterpret_cast<Mock* (*)()>(reinterpret_cast<void*>(GetProcAddress(h, "MockGet"))) : nullptr;
#else
    void* h = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    const auto get = h ? reinterpret_cast<Mock* (*)()>(dlsym(h, "MockGet")) : nullptr;
#endif
    return get ? get() : nullptr;
}

void setPath(const std::string& value) {
#ifdef _WIN32
    _putenv_s("GENICAM_GENTL64_PATH", value.c_str());
#else
    setenv("GENICAM_GENTL64_PATH", value.c_str(), 1);
#endif
}

template <class F>
gtw_status statusOf(F&& f) {
    try {
        f();
        return GTW_OK;
    } catch (const gtw::Error& e) {
        return e.status();
    }
}

}

/**
 * @brief Führt alle Tests aus.
 * @param argc Zahl der Argumente
 * @param argv Pfad des Mock-Producers in argv[1]
 * @return 0 bei Erfolg, 1 bei Fehlern
 */
int run(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::string cti = std::filesystem::absolute(argv[1]).string();
    Mock* mockPointer = loadMock(cti);
    if (!mockPointer) return 2;
    Mock& mock = *mockPointer;

    const std::string xml =
        "<RegisterDescription><Category Name=\"Root\"><pFeature>Width</pFeature><pFeature>PixelFormat</pFeature></Category>"
        "<IntReg Name=\"Width\"><Address>0</Address><Length>4</Length><AccessMode>RW</AccessMode><pPort>Device</pPort></IntReg>"
        "<Integer Name=\"OffsetX\"><Value>0</Value></Integer><Integer Name=\"OffsetY\"><Value>0</Value></Integer><Integer Name=\"Height\"><Value>4</Value><Min>1</Min><Max>4</Max></Integer>"
        "<Float Name=\"ExposureTime\"><Value>100</Value><Min>1</Min><Max>1e6</Max></Float><Boolean Name=\"Flip\"><Value>0</Value></Boolean>"
        "<Enumeration Name=\"PixelFormat\"><EnumEntry Name=\"Mono8\"><Value>0x01080001</Value></EnumEntry><EnumEntry Name=\"Mono16\"><Value>0x01100007</Value></EnumEntry><Value>0x01080001</Value></Enumeration>"
        "<Integer Name=\"PayloadSize\"><Value>32</Value></Integer><Integer Name=\"Run\"><Value>0</Value></Integer>"
        "<Command Name=\"AcquisitionStart\"><pValue>Run</pValue><CommandValue>1</CommandValue></Command><Command Name=\"AcquisitionStop\"><pValue>Run</pValue><CommandValue>0</CommandValue></Command>"
        "<Port Name=\"Device\"/></RegisterDescription>";
    mock.setMemory(256, xml);
    mock.memory[0] = 8;
    char url[64];
    std::snprintf(url, sizeof url, "Local:mock.xml;100;%zx", xml.size());
    mock.setUrls({url});

    // Suchen und auswählen
    setPath("");
    CHECK(gtw::producers().empty() && gtw::list().empty());
    CHECK(statusOf([] { gtw::open(); }) == GTW_ERR_NOT_FOUND);
    const std::string dir = std::filesystem::path(cti).parent_path().string();
#ifdef _WIN32
    setPath("C:\\gibt\\es\\nicht;" + dir + ";" + dir);
#else
    setPath("/gibt/es/nicht:" + dir + ":" + dir);
#endif
    CHECK(gtw::producers().size() == 1);
    CHECK(gtw::list().size() == 3 && gtw::list("|IF1|").size() == 1 && gtw::list("||Modell CAM-A").size() == 2);
    CHECK(gtw::list("mock_PRODUCER||").size() == 3 && gtw::list("GEV||").empty() && gtw::list("mock\"\xC3\xBC\n||").size() == 3 && gtw::list("*|*|*").size() == 3 && gtw::list("||777").empty());
    CHECK(statusOf([] { gtw::open("||gibt-es-nicht"); }) == GTW_ERR_NOT_FOUND);

    {
        gtw::Camera cam = gtw::open("|IF1|CAM-A");
        CHECK(cam && cam.info().interfaceId == "IF1" && cam.info().model == "Modell CAM-A");
        CHECK(!std::strcmp(mock.lastDevice, "IF1/CAM-A"));

        // Features
        CHECK(cam.get<int>("Width") == 8 && static_cast<int64_t>(cam["Width"]) == 8);
        cam.set("Width", 16);
        cam["Height"] = 2;
        cam["PixelFormat"] = "Mono16";
        cam["Flip"] = true;
        cam.set("ExposureTime", 500);  // ganze Zahl an ein Float-Feature
        CHECK(mock.memory[0] == 16 && cam.get<int64_t>("Height") == 2 && cam.get<std::string>("PixelFormat") == "Mono16" && cam.get<bool>("Flip"));
        CHECK(static_cast<double>(cam["ExposureTime"]) == 500 && static_cast<std::string>(cam["ExposureTime"]) == "500");
        CHECK(statusOf([&] { cam.set("ExposureTime", 0.5); }) == GTW_ERR_INVALID_VALUE && statusOf([&] { cam.get<int>("Nix"); }) == GTW_ERR_NOT_FOUND);
        CHECK(cam.has("Width") && !cam.has("Nix") && cam.info("Width").writable() && cam["Height"].info().intMax == 4);
        const auto entries = cam.entries("PixelFormat");
        CHECK(entries.size() == 2 && entries[1].name == "Mono16" && entries[1].value == 0x01100007);
        CHECK(cam.features().size() == 2 && cam.features()[1].name == "PixelFormat");
        cam.setRoi(0, 0, 8, 4);
        CHECK(mock.memory[0] == 8);
        CHECK(cam.xml().find("RegisterDescription") != std::string::npos);
        uint32_t raw = 0;
        cam.read(0, &raw, 4);
        CHECK(raw == 8);

        // Bilder: der Mock füllt jedes Byte mit der Bildnummer
        cam["PixelFormat"] = "Mono8";
        mock.framesToSend = 3;
        gtw::Image copy;
        {
            gtw::Image img = cam.grab();
            CHECK(cam.isRunning() && img && img.width() == 8 && img.height() == 4 && img.frameId() == 1 && img.data()[5] == 1);
            CHECK(img.pixels().size() == 32 && img.mean() == 1 && img.maxValue() == 255);
            copy = img.copy();
            gtw::Image moved = std::move(img);
            CHECK(!img && moved.frameId() == 1);
            CHECK(statusOf([&] { cam.stop(); }) == GTW_ERR_BUSY);  // moved lebt noch
        }
        CHECK(cam.grab().frameId() == 2);
        cam.stop();
        CHECK(!cam.isRunning() && copy.data()[0] == 1 && copy.size() == 32);  // Kopie gilt weiter
        CHECK(statusOf([&] { copy.chunks(); }) == GTW_ERR_UNSUPPORTED);
        const auto file = (std::filesystem::temp_directory_path() / "gtw_test.pgm").string();
        copy.savePgm(file);
        CHECK(std::filesystem::file_size(file) == 32 + std::string("P5\n8 4\n255\n").size());
        std::filesystem::remove(file);
        CHECK(statusOf([&] { cam.grab(10); }) == GTW_ERR_TIMEOUT);  // startet neu, aber kein Bild mehr
        mock.framesToSend = 1;
        const gtw::Image kept = cam.grabCopy(5000);
        CHECK(kept && kept.data()[0] == kept.frameId() % 251);
        cam.stop();  // geht, weil grabCopy den Buffer schon zurückgegeben hat

        gtw::Camera other = std::move(cam);
        CHECK(!cam && other && statusOf([&] { cam.get<int>("Width"); }) == GTW_ERR_INVALID_ARGUMENT);
    }
    CHECK(mock.devices == 0 && mock.systems == 0 && mock.inits == mock.closes);

    // Entpacken, mit selbst gebauten Bildern über gtw_frame_info
    const auto unpack = [](uint32_t pf, uint32_t w, uint32_t h, std::vector<unsigned char> bytes) {
        gtw_frame_info i{};
        i.struct_size = sizeof i;
        i.pixel_format = pf;
        i.width = w;
        i.height = h;
        const uint64_t bits = uint64_t{w} * (pf >> 16 & 0xFF);
        i.stride = bits % 8 ? 0 : static_cast<size_t>(bits / 8);
        i.data = bytes.data();
        i.size = bytes.size();
        return gtw::detail::unpackForTest(i);
    };
    CHECK(unpack(0x01080001, 2, 1, {7, 200}) == (std::vector<uint16_t>{7, 200}));
    CHECK(unpack(0x01100005, 2, 1, {0x34, 0x0B, 0xFF, 0x0F}) == (std::vector<uint16_t>{0xB34, 0xFFF}));  // Mono12
    CHECK(unpack(0x010C0006, 2, 1, {0xAB, 0x21, 0xCD}) == (std::vector<uint16_t>{0xAB1, 0xCD2}));      // Mono12Packed (GEV)
    CHECK(unpack(0x010C0004, 2, 1, {0xAB, 0x21, 0xCD}) == (std::vector<uint16_t>{0x2AD, 0x336}));      // Mono10Packed (GEV)
    CHECK(unpack(0x010C0047, 2, 1, {0xBC, 0x1A, 0x23}) == (std::vector<uint16_t>{0xABC, 0x231}));      // Mono12p
    CHECK(unpack(0x010A0046, 4, 1, {0x01, 0x08, 0x30, 0x00, 0x40}) == (std::vector<uint16_t>{1, 2, 3, 0x100}));  // Mono10p
    CHECK(unpack(0x010C0047, 3, 1, {0xBC, 0x1A, 0x23, 0x45, 0x06}) == (std::vector<uint16_t>{0xABC, 0x231, 0x645}));  // ungerade Breite
    CHECK(statusOf([&] { unpack(0x02180014, 1, 1, {1, 2, 3}); }) == GTW_ERR_UNSUPPORTED);
    CHECK(statusOf([&] { unpack(0x01100007, 2, 2, {1, 2, 3}); }) == GTW_ERR_INVALID_DATA);
    return failures ? 1 : 0;
}

/**
 * @brief Führt run() aus und meldet unerwartete Ausnahmen.
 * @param argc Zahl der Argumente
 * @param argv Pfad des Mock-Producers in argv[1]
 * @return 0 bei Erfolg, 1 bei Fehlern
 */
int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::printf("Ausnahme: %s\n", e.what());
        return 1;
    }
}
