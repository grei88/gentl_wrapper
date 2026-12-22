/**
 * @file producer.cpp
 * @brief Producer laden, Kameras suchen und öffnen.
 */
#include "producer.h"

#include "error.h"
#include "fetch.h"
#include "text.h"

#include <chrono>
#include <condition_variable>
#include <thread>

namespace gtwlib {

using namespace gentl;

namespace {

// Geladene Producer, Schlüssel ist das Handle der Bibliothek. Ein Eintrag verschwindet erst nach GCCloseLib.
// Wird nie zerstört, damit auch ein spätes Schließen beim Programmende funktioniert.
struct Registry {
    std::mutex mutex;
    std::condition_variable closed;
    std::map<void*, std::weak_ptr<Producer>> entries;
};
Registry& registry() {
    static Registry& r = *new Registry;
    return r;
}

}

std::shared_ptr<Producer> Producer::open(const std::string& utf8Path) {
    Registry& r = registry();
    std::unique_lock<std::mutex> lock(r.mutex);
    const Library library = loadProducer(std::filesystem::u8path(utf8Path));
    for (auto it = r.entries.find(library.handle); it != r.entries.end(); it = r.entries.find(library.handle)) {
        if (auto existing = it->second.lock()) return existing;
        r.closed.wait(lock);  // ein anderer Thread schließt den Producer gerade
    }
    std::unique_ptr<Producer> created(new Producer(library));
    const std::shared_ptr<Producer> producer(created.release(), [handle = library.handle](Producer* p) {
        delete p;
        Registry& reg = registry();
        const std::lock_guard<std::mutex> guard(reg.mutex);
        reg.entries.erase(handle);
        reg.closed.notify_all();
    });
    r.entries[library.handle] = producer;
    return producer;
}

Producer::Producer(const Library& library) : lib(library) {
    const Error rc = lib.api.GCInitLib();
    if (rc == errResourceInUse)
        throw Failure(GTW_ERR_BUSY, "GCInitLib: the producer is already used elsewhere in this program. "
                                    "Workaround: load a copy of the .cti.");
    check(lib.api, rc, "GCInitLib");
    try {
        check(lib.api, lib.api.TLOpen(&system), "TLOpen");
    } catch (...) {
        lib.api.GCCloseLib();
        throw;
    }
}

Producer::~Producer() {
    for (const auto& [id, handle] : interfaces) lib.api.IFClose(handle);
    lib.api.TLClose(system);
    lib.api.GCCloseLib();
}

Handle Producer::openInterface(const std::string& id) {
    const auto it = interfaces.find(id);
    if (it != interfaces.end()) return it->second;
    Handle handle = nullptr;
    check(lib.api, lib.api.TLOpenInterface(system, id.c_str(), &handle), "TLOpenInterface");
    interfaces.emplace(id, handle);
    return handle;
}

std::vector<CameraEntry> Producer::enumerate(uint64_t timeoutMs) {
    const std::lock_guard<std::mutex> lock(mutex);
    const Api& api = lib.api;
    Bool8 changed = 0;
    uint32_t count = 0;
    check(api, api.TLUpdateInterfaceList(system, &changed, timeoutMs), "TLUpdateInterfaceList");
    check(api, api.TLGetNumInterfaces(system, &count), "TLGetNumInterfaces");

    std::vector<CameraEntry> cameras;
    uint32_t usable = 0;
    std::unique_ptr<Failure> firstProblem;
    for (uint32_t i = 0; i < count; ++i) {
        // Ein einzelnes defektes oder belegtes Interface darf die übrigen Kameras nicht verdecken.
        try {
            std::string id;
            check(api, fetchText([&](char* b, size_t* n) { return api.TLGetInterfaceID(system, i, b, n); }, id), "TLGetInterfaceID");
            const Handle iface = openInterface(id);
            uint32_t devices = 0;
            check(api, api.IFUpdateDeviceList(iface, &changed, timeoutMs), "IFUpdateDeviceList");
            check(api, api.IFGetNumDevices(iface, &devices), "IFGetNumDevices");
            for (uint32_t d = 0; d < devices; ++d) {
                CameraEntry c;
                c.interfaceId = id;
                check(api, fetchText([&](char* b, size_t* n) { return api.IFGetDeviceID(iface, d, b, n); }, c.id), "IFGetDeviceID");
                const auto info = [&](Cmd cmd) {
                    std::string text;
                    DataType type = typeUnknown;
                    const Error rc = fetchText([&](char* b, size_t* n) { return api.IFGetDeviceInfo(iface, c.id.c_str(), cmd, &type, b, n); }, text);
                    return rc == errSuccess && type == typeString ? toUtf8(text) : std::string();
                };
                c.vendor = info(deviceVendor);
                c.model = info(deviceModel);
                c.serial = info(deviceSerialNumber);
                c.version = info(deviceVersion);
                c.userName = info(deviceUserDefinedName);
                c.displayName = info(deviceDisplayName);
                c.tlType = info(deviceTlType);
                int32_t status = statusUnknown;
                size_t size = sizeof status;
                DataType type = typeUnknown;
                if (api.IFGetDeviceInfo(iface, c.id.c_str(), deviceAccessStatus, &type, &status, &size) == errSuccess) c.accessStatus = status;
                cameras.push_back(std::move(c));
            }
            ++usable;
        } catch (const Failure& e) {
            if (!firstProblem) firstProblem = std::make_unique<Failure>(e);
        }
    }
    if (usable == 0 && firstProblem) throw Failure(*firstProblem);
    return cameras;
}

std::string Producer::info(Cmd cmd) const {
    if (!lib.api.TLGetInfo) return {};
    std::string text;
    DataType type = typeUnknown;
    const Error rc = fetchText([&](char* b, size_t* n) { return lib.api.TLGetInfo(system, cmd, &type, b, n); }, text);
    return rc == errSuccess && type == typeString ? toUtf8(text) : std::string();
}

Producer::OpenDevice Producer::openDevice(const CameraEntry& camera, int32_t access) {
    const std::lock_guard<std::mutex> lock(mutex);
    OpenDevice result{openInterface(camera.interfaceId), nullptr};
    check(lib.api, lib.api.IFOpenDevice(result.iface, camera.id.c_str(), access, &result.device), "IFOpenDevice");
    return result;
}

Camera::Camera(std::shared_ptr<Producer> p, const CameraEntry& entry, int32_t access) : producer(std::move(p)), api(producer->api()) {
    const auto opened = producer->openDevice(entry, access);
    device = opened.device;
    try {
        Handle port = nullptr;
        check(api, api.DevGetPort(device, &port), "DevGetPort");
        const auto add = [&](ModuleId id, Handle h, bool readOnly) { modules[static_cast<size_t>(id)] = std::make_unique<Module>(api, h, readOnly, writes, 0); };
        add(ModuleId::camera, port, access == accessReadOnly);
        add(ModuleId::system, producer->systemHandle(), false);
        add(ModuleId::iface, opened.iface, false);
        add(ModuleId::device, device, false);
        cameraEvents = std::make_unique<Events>(api, device);
    } catch (...) {
        api.DevClose(device);
        throw;
    }
}

Camera::~Camera() {
    cameraEvents.reset();
    dataStream.reset();
    api.DevClose(device);
}

Module& Camera::module(ModuleId id) {
    if (id == ModuleId::stream) stream();  // dieses Modul gibt es erst mit offenem Datenstrom
    return *modules[static_cast<size_t>(id)];
}

void Camera::setCache(uint32_t maxAgeMs) {
    const std::lock_guard<std::mutex> lock(streamMutex);
    cacheAge = maxAgeMs;
    for (const auto& m : modules)
        if (m) m->setCache(maxAgeMs);
}

Stream& Camera::stream() {
    const std::lock_guard<std::mutex> lock(streamMutex);
    if (!dataStream) {
        auto opened = std::make_unique<Stream>(
            api, device, [this](const std::function<void(NodeMap&)>& action) { action(module(ModuleId::camera).features().map); }, [this] { adjustPacketSize(); });
        modules[static_cast<size_t>(ModuleId::stream)] = std::make_unique<Module>(api, opened->handle(), false, writes, cacheAge);
        dataStream = std::move(opened);
    }
    return *dataStream;
}

// Der GigE-Producer von Vimba X liefert sonst je nach Paketgröße der Kamera Bilder ohne Inhalt.
void Camera::adjustPacketSize() {
    if (packetSizeChosen) return;
    packetSizeChosen = true;
    try {
        Module& m = module(ModuleId::stream);
        int n = 0;
        int64_t written = 0;
        {
            const auto f = m.features();
            n = f->find("GVSPAdjustPacketSize");
            written = f->execute(n);
        }
        for (int i = 0; i < 500 && !m.features()->isDone(n, written); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    } catch (const Failure&) {
        // Die meisten Producer haben den Befehl nicht oder stellen die Größe selbst ein.
    }
}

Stream* Camera::openStream() {
    const std::lock_guard<std::mutex> lock(streamMutex);
    return dataStream.get();
}

}
