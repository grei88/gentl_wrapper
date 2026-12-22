/**
 * @file test_dynamic.cpp
 * @brief Testet gtw.hpp mit GTW_DYNAMIC, also ohne gelinkte Bibliothek. Wird auch mit MinGW übersetzt.
 *
 * Den Mock-Producer steuern nur seine C-Funktionen, weil er mit einem anderen Compiler gebaut sein kann. Das Programm liegt
 * in einem Verzeichnis ohne gtw.dll.
 */
#include "gtw.hpp"

#include "check.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX  // MinGW setzt es selbst
#define NOMINMAX
#endif
#include <windows.h>  // nach gtw.hpp: Die dortigen eigenen Deklarationen müssen dazu passen
#endif

namespace {

void* open(const std::string& file) {
#ifdef _WIN32
    return reinterpret_cast<void*>(LoadLibraryA(file.c_str()));
#else
    return dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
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
        std::printf("Gemeldet: %s\n", e.what());
        return e.status();
    }
}

}

/**
 * @brief Führt alle Tests aus.
 * @param argc Zahl der Argumente
 * @param argv Pfad des Mock-Producers in argv[1], der gtw.dll in argv[2]
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int run(int argc, char** argv) {
    if (argc < 3) return 2;
    const std::string cti = std::filesystem::absolute(argv[1]).string();
    void* module = open(cti);
    if (!module) return 2;
    const auto setXml = reinterpret_cast<void (*)(const char*)>(gtw::detail::findSymbol(module, "MockSetXml"));
    const auto set = reinterpret_cast<int (*)(const char*, int)>(gtw::detail::findSymbol(module, "MockSet"));
    const auto openCount = reinterpret_cast<int (*)()>(gtw::detail::findSymbol(module, "MockOpenCount"));
    if (!setXml || !set || !openCount) return 2;

    // Ohne DLL: klare Fehler, leere Objekte bleiben erlaubt
    {
        gtw::Image image;
        gtw::Camera camera;
        gtw::File file;
        image = gtw::Image();
        camera = gtw::Camera();
        file = gtw::File();
        CHECK(!image && !camera);
    }
    CHECK(statusOf([] { gtw::list(); }) == GTW_ERR_LOAD);
    CHECK(statusOf([] { gtw::open(); }) == GTW_ERR_LOAD);
    CHECK(statusOf([] { gtw::loadLibrary("gibt/es/nicht.dll"); }) == GTW_ERR_LOAD);
    CHECK(statusOf([&] { gtw::loadLibrary(cti); }) == GTW_ERR_LOAD);  // lädt, ist aber die falsche

    // Nach einem Fehler geht es mit dem richtigen Pfad
    CHECK(statusOf([&] { gtw::loadLibrary(argv[2]); }) == GTW_OK);
    CHECK(statusOf([] { gtw::loadLibrary("gibt/es/nicht.dll"); }) == GTW_OK);  // schon geladen, ohne Wirkung
    CHECK(gtw::gtw_version() == (GTW_VERSION_MAJOR << 16 | GTW_VERSION_MINOR << 8 | GTW_VERSION_PATCH));

    setXml("<RegisterDescription><Category Name=\"Root\"><pFeature>Width</pFeature></Category>"
           "<IntReg Name=\"Width\"><Address>0</Address><Length>4</Length><AccessMode>RW</AccessMode><pPort>Device</pPort></IntReg>"
           "<Integer Name=\"Height\"><Value>4</Value></Integer><Float Name=\"ExposureTime\"><Value>100</Value><Min>1</Min><Max>1e6</Max></Float>"
           "<Enumeration Name=\"PixelFormat\"><EnumEntry Name=\"Mono8\"><Value>0x01080001</Value></EnumEntry><Value>0x01080001</Value></Enumeration>"
           "<Integer Name=\"PayloadSize\"><Value>32</Value></Integer><Integer Name=\"Run\"><Value>0</Value></Integer>"
           "<Command Name=\"AcquisitionStart\"><pValue>Run</pValue><CommandValue>1</CommandValue></Command>"
           "<Command Name=\"AcquisitionStop\"><pValue>Run</pValue><CommandValue>0</CommandValue></Command><Port Name=\"Device\"/></RegisterDescription>");
    setPath(std::filesystem::path(cti).parent_path().string());
    CHECK(gtw::list().size() == 3);
    {
        gtw::Camera cam = gtw::open("|IF1|CAM-A");
        CHECK(cam.info().interfaceId == "IF1" && cam.info().model == "Modell CAM-A");
        cam["Width"] = 8;
        cam.set("ExposureTime", 500);
        CHECK(cam.get<int>("Width") == 8 && cam.get<double>("ExposureTime") == 500 && cam.get<std::string>("PixelFormat") == "Mono8");
        CHECK(statusOf([&] { cam.get<int>("Nix"); }) == GTW_ERR_NOT_FOUND);  // Text kommt aus der DLL
        CHECK(cam.entries("PixelFormat").size() == 1 && cam.features().size() == 1);
        CHECK(cam.categories().empty() && cam.selected("Width").empty());
        uint32_t raw = 0;
        CHECK(gtw::gtw_read(cam.get(), 0, &raw, sizeof raw) == GTW_OK && raw == 8);
        set("framesToSend", 2);
        {
            const gtw::Image image = cam.grab();
            CHECK(image.width() == 8 && image.height() == 4 && image.frameId() == 1 && image.mean() == 1);
        }
        CHECK(cam.grabCopy().frameId() == 2);
        CHECK(statusOf([&] { cam.grab(10); }) == GTW_ERR_TIMEOUT);
    }
    CHECK(openCount() == 0);
    return failures ? 1 : 0;
}

/**
 * @brief Führt run() aus und meldet unerwartete Ausnahmen.
 * @param argc Zahl der Argumente
 * @param argv Siehe run()
 * @return 0 bei Erfolg, sonst siehe run()
 */
int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::printf("Ausnahme: %s\n", e.what());
        return 1;
    }
}
