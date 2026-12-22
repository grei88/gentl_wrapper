/**
 * @file api.cpp
 * @brief C-API: prüft Parameter und übersetzt Ausnahmen in gtw_status. Keine Ausnahme verlässt diese Datei.
 */
#include "gentl_wrapper.h"

#include "camerafile.h"
#include "error.h"
#include "producer.h"
#include "text.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <new>
#include <thread>

/// @brief Ein System der C-API: gemeinsamer Producer und eigene Kameraliste.
struct gtw_system {
    std::shared_ptr<gtwlib::Producer> producer;  ///< Der Producer, von allen Systemen derselben .cti geteilt
    std::mutex mutex;                            ///< Schützt cameras
    std::vector<gtwlib::CameraEntry> cameras;    ///< Ergebnis des letzten gtw_system_refresh()
};

/// @brief Eine Kamera der C-API.
struct gtw_camera {
    /**
     * @brief Öffnet die Kamera.
     * @param producer Der Producer
     * @param entry    Die Kamera
     * @param access   DEVICE_ACCESS_FLAGS
     */
    gtw_camera(std::shared_ptr<gtwlib::Producer> producer, const gtwlib::CameraEntry& entry, int32_t access) : impl(std::move(producer), entry, access) {}
    gtwlib::Camera impl;  ///< Die Umsetzung
};

/// @brief Eine Datei der C-API.
struct gtw_file {
    gtwlib::CameraFile impl;  ///< Die Umsetzung
};

namespace {

using gtwlib::Failure;

// Fester Speicher: Das Melden eines Fehlers darf selbst nicht scheitern.
thread_local char lastError[2048] = "";

gtw_status report(gtw_status status, const char* text) noexcept {
    size_t n = std::min(std::strlen(text), sizeof lastError - 1);
    if (text[n])  // gekürzt: kein UTF-8-Zeichen zerteilen
        while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) --n;
    std::memcpy(lastError, text, n);
    lastError[n] = 0;
    return status;
}

template <class F>
gtw_status guarded(F&& f) noexcept {
    try {
        f();
        return GTW_OK;
    } catch (const Failure& e) {
        return report(e.status, e.what());
    } catch (const std::bad_alloc&) {
        return report(GTW_ERR_OUT_OF_MEMORY, "Out of memory");
    } catch (const std::exception& e) {
        return report(GTW_ERR_INTERNAL, e.what());
    } catch (...) {
        return report(GTW_ERR_INTERNAL, "Unknown internal error");
    }
}

void require(bool ok, const char* text) {
    if (!ok) throw Failure(GTW_ERR_INVALID_ARGUMENT, text);
}

template <size_t N>
void copyId(const std::string& id, char (&out)[N]) {
    const std::string text = gtwlib::toUtf8(id);
    if (text.size() >= N) throw Failure(GTW_ERR_BUFFER_TOO_SMALL, "The producer's ID is too long: " + text);
    gtwlib::copyText(text, out, N);
}

template <size_t N>
void copyField(const std::string& s, char (&out)[N]) { gtwlib::copyText(s, out, N); }

// Namen werden für weitere Aufrufe gebraucht, deshalb nicht kürzen.
template <size_t N>
void copyName(const std::string& s, char (&out)[N]) {
    if (s.size() >= N) throw Failure(GTW_ERR_BUFFER_TOO_SMALL, "Name is too long: " + s);
    gtwlib::copyText(s, out, N);
}

// smallest ist die Größe der ersten Fassung des Structs. Kommen Felder dazu, bleibt diese Grenze stehen.
template <class T>
void deliverStruct(T& result, T* out, size_t smallest) {
    const size_t size = out->struct_size;
    require(size >= smallest, "struct_size is not set");
    result.struct_size = size;
    std::memcpy(out, &result, std::min(size, sizeof result));
}

void deliverText(const std::string& text, char* buffer, size_t* size) {
    const size_t capacity = *size;
    *size = text.size() + 1;
    if (!buffer) return;
    if (capacity < text.size() + 1) throw Failure(GTW_ERR_BUFFER_TOO_SMALL, "Buffer is too small");
    std::memcpy(buffer, text.c_str(), text.size() + 1);
}

const char* const modulePrefixes[] = {"", "System:", "Interface:", "Device:", "Stream:"};  // nach ModuleId

// Zerlegt "Stream:Name" in Modul und Namen.
gtwlib::ModuleId splitName(const char*& name) {
    for (int i = 1; i < 5; ++i) {
        const size_t n = std::strlen(modulePrefixes[i]);
        if (std::strncmp(name, modulePrefixes[i], n) == 0) {
            name += n;
            return static_cast<gtwlib::ModuleId>(i);
        }
    }
    return gtwlib::ModuleId::camera;
}

// Ruft action(NodeMap&, Knoten, Modul) auf. argument ist der letzte Zeiger des Aufrufs, er darf nicht fehlen.
template <class F>
gtw_status withModule(gtw_camera* camera, const char* name, const void* argument, F&& action) {
    return guarded([&] {
        require(camera && name && argument, "camera, name or value is missing");
        const gtwlib::ModuleId module = splitName(name);
        const auto f = camera->impl.module(module).features();
        action(f.map, f->find(name), module);
    });
}
template <class F>
gtw_status withFeature(gtw_camera* camera, const char* name, const void* argument, F&& action) {
    return withModule(camera, name, argument, [&](gtwlib::NodeMap& map, int n, gtwlib::ModuleId) { action(map, n); });
}
// Zum Schreiben: merkt sich zusätzlich, ob der Benutzer die Paketgröße selbst festlegt.
template <class F>
gtw_status changeFeature(gtw_camera* camera, const char* name, const void* argument, F&& action) {
    const gtw_status s = withFeature(camera, name, argument, action);
    if (s == GTW_OK && (!std::strcmp(name, "GevSCPSPacketSize") || !std::strcmp(name, "Stream:GVSPPacketSize"))) camera->impl.keepPacketSize();
    return s;
}

gtw_feature_type typeOf(gtwlib::NodeType t) {
    using T = gtwlib::NodeType;
    switch (t) {
    case T::integer:
    case T::intReg:
    case T::maskedIntReg:
    case T::intSwissKnife:
    case T::intConverter: return GTW_TYPE_INT;
    case T::floatNode:
    case T::floatReg:
    case T::swissKnife:
    case T::converter: return GTW_TYPE_FLOAT;
    case T::boolean: return GTW_TYPE_BOOL;
    case T::enumeration: return GTW_TYPE_ENUM;
    case T::string:
    case T::stringReg: return GTW_TYPE_STRING;
    case T::command: return GTW_TYPE_COMMAND;
    case T::rawRegister: return GTW_TYPE_REGISTER;
    default: return GTW_TYPE_UNKNOWN;
    }
}

// Verweise auf Knoten, die in der XML fehlen, entfallen.
std::vector<int> selectedNodes(const gtwlib::NodeMap& map, const gtwlib::Node& node) {
    std::vector<int> result;
    for (int n : node.selected)
        if (map.node(n).type != gtwlib::NodeType::missing) result.push_back(n);
    return result;
}

void describe(gtwlib::NodeMap& map, int n, int category, gtwlib::ModuleId module, gtw_feature* out) {
    const gtwlib::Node& node = map.node(n);
    gtw_feature f{};
    copyName(modulePrefixes[static_cast<int>(module)] + node.name, f.name);
    copyField(node.displayName.empty() ? node.name : node.displayName, f.display_name);
    if (category >= 0) copyName(map.node(category).name, f.category);
    copyField(node.unit, f.unit);
    copyField(node.description.empty() ? node.toolTip : node.description, f.description);
    f.visibility = node.visibility;
    f.representation = node.representation;
    f.is_selector = selectedNodes(map, node).empty() ? 0 : 1;
    f.entry_count = node.entries.size();
    f.int_inc = 1;
    if (node.problem.empty()) {
        f.type = typeOf(node.type);
        const gtwlib::Access access = map.access(n);
        f.access = static_cast<gtw_feature_access>(access);
        if (gtwlib::canRead(access) || gtwlib::canWrite(access)) {
            if (f.type == GTW_TYPE_INT) {
                const gtwlib::IntRange r = map.intRange(n);
                f.int_min = r.min;
                f.int_max = r.max;
                f.int_inc = r.inc;
                f.has_range = 1;
            } else if (f.type == GTW_TYPE_FLOAT) {
                const gtwlib::FloatRange r = map.floatRange(n);
                f.float_min = r.min;
                f.float_max = r.max;
                f.has_range = 1;
            }
        }
    }
    deliverStruct(f, out, offsetof(gtw_feature, entry_count) + sizeof f.entry_count);
}

}

uint32_t gtw_version(void) { return GTW_VERSION_MAJOR << 16 | GTW_VERSION_MINOR << 8 | GTW_VERSION_PATCH; }

const char* gtw_last_error(void) { return lastError; }

gtw_status gtw_system_open(const char* cti_path, gtw_system** out) {
    if (out) *out = nullptr;
    return guarded([&] {
        require(cti_path && *cti_path && out, "gtw_system_open: cti_path or out is missing");
        auto system = std::make_unique<gtw_system>();
        system->producer = gtwlib::Producer::open(cti_path);
        *out = system.release();
    });
}

void gtw_system_close(gtw_system* system) { delete system; }

gtw_status gtw_system_refresh(gtw_system* system, uint32_t timeout_ms, size_t* count) {
    if (count) *count = 0;
    return guarded([&] {
        require(system, "gtw_system_refresh: system is missing");
        auto cameras = system->producer->enumerate(timeout_ms);
        const std::lock_guard<std::mutex> lock(system->mutex);
        system->cameras = std::move(cameras);
        if (count) *count = system->cameras.size();
    });
}

gtw_status gtw_system_camera_info(gtw_system* system, size_t index, gtw_camera_info* info) {
    return guarded([&] {
        require(system && info, "gtw_system_camera_info: system or info is missing");
        gtw_camera_info result{};
        {
            const std::lock_guard<std::mutex> lock(system->mutex);
            if (index >= system->cameras.size()) throw Failure(GTW_ERR_NOT_FOUND, "gtw_system_camera_info: index is too large");
            const gtwlib::CameraEntry& c = system->cameras[index];
            copyId(c.id, result.id);
            copyId(c.interfaceId, result.interface_id);
            copyField(c.vendor, result.vendor);
            copyField(c.model, result.model);
            copyField(c.serial, result.serial);
            copyField(c.version, result.version);
            copyField(c.userName, result.user_name);
            copyField(c.displayName, result.display_name);
            copyField(c.tlType, result.tl_type);
            result.access_status = c.accessStatus;  // Werte wie im GenTL-Standard
        }
        deliverStruct(result, info, offsetof(gtw_camera_info, access_status) + sizeof result.access_status);
    });
}

gtw_status gtw_system_get_info(gtw_system* system, gtw_system_info* info) {
    return guarded([&] {
        require(system && info, "gtw_system_get_info: system or info is missing");
        const gtwlib::Producer& p = *system->producer;
        gtw_system_info result{};
        copyField(p.info(gtwlib::gentl::tlId), result.id);
        copyField(p.info(gtwlib::gentl::tlVendor), result.vendor);
        copyField(p.info(gtwlib::gentl::tlModel), result.model);
        copyField(p.info(gtwlib::gentl::tlVersion), result.version);
        copyField(p.info(gtwlib::gentl::tlType), result.tl_type);
        copyField(p.info(gtwlib::gentl::tlName), result.name);
        copyField(p.info(gtwlib::gentl::tlDisplayName), result.display_name);
        copyField(p.info(gtwlib::gentl::tlPathName), result.path);
        deliverStruct(result, info, offsetof(gtw_system_info, path) + sizeof result.path);
    });
}

gtw_status gtw_camera_open(gtw_system* system, const char* interface_id, const char* camera_id, gtw_access access, gtw_camera** out) {
    if (out) *out = nullptr;
    return guarded([&] {
        require(system && camera_id && out, "gtw_camera_open: system, camera_id or out is missing");
        int32_t mode = 0;
        switch (access) {
        case GTW_ACCESS_READ_ONLY: mode = gtwlib::gentl::accessReadOnly; break;
        case GTW_ACCESS_CONTROL: mode = gtwlib::gentl::accessControl; break;
        case GTW_ACCESS_EXCLUSIVE: mode = gtwlib::gentl::accessExclusive; break;
        default: require(false, "gtw_camera_open: unknown value for access");
        }
        gtwlib::CameraEntry entry;
        {
            const std::lock_guard<std::mutex> lock(system->mutex);
            const auto it = std::find_if(system->cameras.begin(), system->cameras.end(), [&](const gtwlib::CameraEntry& c) {
                return gtwlib::toUtf8(c.id) == camera_id && (!interface_id || gtwlib::toUtf8(c.interfaceId) == interface_id);
            });
            if (it == system->cameras.end())
                throw Failure(GTW_ERR_NOT_FOUND, std::string("Camera is not in the list (was gtw_system_refresh called?): ") + camera_id);
            entry = *it;
        }
        *out = new gtw_camera(system->producer, entry, mode);
    });
}

void gtw_camera_close(gtw_camera* camera) { delete camera; }

gtw_status gtw_read(gtw_camera* camera, uint64_t address, void* data, size_t size) {
    return guarded([&] {
        require(camera && data && size, "gtw_read: camera, data or size is missing");
        camera->impl.module(gtwlib::ModuleId::camera).read(address, data, size);
    });
}

gtw_status gtw_write(gtw_camera* camera, uint64_t address, const void* data, size_t size) {
    return guarded([&] {
        require(camera && data && size, "gtw_write: camera, data or size is missing");
        camera->impl.module(gtwlib::ModuleId::camera).write(address, data, size);
    });
}

gtw_status gtw_camera_xml(gtw_camera* camera, char* buffer, size_t* size) {
    return guarded([&] {
        require(camera && size, "gtw_camera_xml: camera or size is missing");
        deliverText(camera->impl.module(gtwlib::ModuleId::camera).xml(), buffer, size);
    });
}

gtw_status gtw_feature_count(gtw_camera* camera, size_t* count) { return gtw_module_feature_count(camera, GTW_MODULE_CAMERA, count); }

gtw_status gtw_feature_by_index(gtw_camera* camera, size_t index, gtw_feature* feature) {
    return gtw_module_feature_by_index(camera, GTW_MODULE_CAMERA, index, feature);
}

gtw_status gtw_module_feature_count(gtw_camera* camera, gtw_module module, size_t* count) {
    return guarded([&] {
        require(camera && count, "camera or count is missing");
        require(module >= GTW_MODULE_CAMERA && module <= GTW_MODULE_STREAM, "unknown value for module");
        *count = camera->impl.module(static_cast<gtwlib::ModuleId>(module)).features()->features().size();
    });
}

gtw_status gtw_module_feature_by_index(gtw_camera* camera, gtw_module module, size_t index, gtw_feature* feature) {
    return guarded([&] {
        require(camera && feature, "camera or feature is missing");
        require(module >= GTW_MODULE_CAMERA && module <= GTW_MODULE_STREAM, "unknown value for module");
        const auto id = static_cast<gtwlib::ModuleId>(module);
        const auto f = camera->impl.module(id).features();
        if (index >= f->features().size()) throw Failure(GTW_ERR_NOT_FOUND, "index is too large");
        const gtwlib::Feature& entry = f->features()[index];
        describe(f.map, entry.node, entry.category, id, feature);
    });
}

gtw_status gtw_category_count(gtw_camera* camera, gtw_module module, size_t* count) {
    return guarded([&] {
        require(camera && count, "camera or count is missing");
        require(module >= GTW_MODULE_CAMERA && module <= GTW_MODULE_STREAM, "unknown value for module");
        *count = camera->impl.module(static_cast<gtwlib::ModuleId>(module)).features()->categories().size();
    });
}

gtw_status gtw_category_by_index(gtw_camera* camera, gtw_module module, size_t index, gtw_category* category) {
    return guarded([&] {
        require(camera && category, "camera or category is missing");
        require(module >= GTW_MODULE_CAMERA && module <= GTW_MODULE_STREAM, "unknown value for module");
        const auto f = camera->impl.module(static_cast<gtwlib::ModuleId>(module)).features();
        if (index >= f->categories().size()) throw Failure(GTW_ERR_NOT_FOUND, "index is too large");
        const gtwlib::Category& entry = f->categories()[index];
        const gtwlib::Node& node = f->node(entry.node);
        gtw_category c{};
        copyName(node.name, c.name);
        copyField(node.displayName.empty() ? node.name : node.displayName, c.display_name);
        if (entry.parent >= 0) copyName(f->node(entry.parent).name, c.parent);
        copyField(node.description.empty() ? node.toolTip : node.description, c.description);
        c.visibility = node.visibility;
        deliverStruct(c, category, offsetof(gtw_category, visibility) + sizeof c.visibility);
    });
}

gtw_status gtw_selected_count(gtw_camera* camera, const char* name, size_t* count) {
    return withFeature(camera, name, count, [&](gtwlib::NodeMap& map, int n) { *count = selectedNodes(map, map.node(n)).size(); });
}

gtw_status gtw_selected_by_index(gtw_camera* camera, const char* name, size_t index, char* buffer, size_t* size) {
    return withModule(camera, name, size, [&](gtwlib::NodeMap& map, int n, gtwlib::ModuleId module) {
        const std::vector<int> selected = selectedNodes(map, map.node(n));
        if (index >= selected.size()) throw Failure(GTW_ERR_NOT_FOUND, "gtw_selected_by_index: index is too large");
        deliverText(modulePrefixes[static_cast<int>(module)] + map.node(selected[index]).name, buffer, size);
    });
}

gtw_status gtw_feature_by_name(gtw_camera* camera, const char* name, gtw_feature* feature) {
    return withModule(camera, name, feature, [&](gtwlib::NodeMap& map, int n, gtwlib::ModuleId module) { describe(map, n, map.categoryOf(n), module, feature); });
}

gtw_status gtw_enum_entry_at(gtw_camera* camera, const char* name, size_t index, gtw_enum_entry* entry) {
    return withFeature(camera, name, entry, [&](gtwlib::NodeMap& map, int n) {
        const gtwlib::Node& node = map.node(n);
        if (node.type != gtwlib::NodeType::enumeration) throw Failure(GTW_ERR_WRONG_TYPE, node.name + ": is not an enumeration");
        if (index >= node.entries.size()) throw Failure(GTW_ERR_NOT_FOUND, "gtw_enum_entry_at: index is too large");
        const gtwlib::EnumEntry& e = node.entries[index];
        gtw_enum_entry result{};
        copyName(e.name, result.name);
        copyField(e.displayName.empty() ? e.name : e.displayName, result.display_name);
        result.value = e.value;
        result.is_available = map.entryAvailable(e) ? 1 : 0;
        deliverStruct(result, entry, offsetof(gtw_enum_entry, is_available) + sizeof result.is_available);
    });
}

gtw_status gtw_get_int(gtw_camera* camera, const char* name, int64_t* value) {
    return withFeature(camera, name, value, [&](gtwlib::NodeMap& map, int n) { *value = map.getInt(n); });
}
gtw_status gtw_set_int(gtw_camera* camera, const char* name, int64_t value) {
    return changeFeature(camera, name, &value, [&](gtwlib::NodeMap& map, int n) { map.setInt(n, value); });
}
gtw_status gtw_get_float(gtw_camera* camera, const char* name, double* value) {
    return withFeature(camera, name, value, [&](gtwlib::NodeMap& map, int n) { *value = map.getFloat(n); });
}
gtw_status gtw_set_float(gtw_camera* camera, const char* name, double value) {
    return changeFeature(camera, name, &value, [&](gtwlib::NodeMap& map, int n) { map.setFloat(n, value); });
}
gtw_status gtw_get_bool(gtw_camera* camera, const char* name, int32_t* value) {
    return withFeature(camera, name, value, [&](gtwlib::NodeMap& map, int n) { *value = map.getBool(n) ? 1 : 0; });
}
gtw_status gtw_set_bool(gtw_camera* camera, const char* name, int32_t value) {
    return changeFeature(camera, name, &value, [&](gtwlib::NodeMap& map, int n) { map.setBool(n, value != 0); });
}
gtw_status gtw_get_string(gtw_camera* camera, const char* name, char* buffer, size_t* size) {
    return withFeature(camera, name, size, [&](gtwlib::NodeMap& map, int n) { deliverText(map.getString(n), buffer, size); });
}
gtw_status gtw_set_string(gtw_camera* camera, const char* name, const char* value) {
    return changeFeature(camera, name, value, [&](gtwlib::NodeMap& map, int n) { map.setString(n, value); });
}

gtw_status gtw_get_data(gtw_camera* camera, const char* name, void* data, size_t* size) {
    return withFeature(camera, name, size, [&](gtwlib::NodeMap& map, int n) {
        const size_t capacity = *size;
        *size = map.dataLength(n);
        if (!data) return;
        if (capacity < *size) throw Failure(GTW_ERR_BUFFER_TOO_SMALL, "Buffer is too small");
        map.getData(n, data, *size);
    });
}
gtw_status gtw_set_data(gtw_camera* camera, const char* name, const void* data, size_t size) {
    return changeFeature(camera, name, data, [&](gtwlib::NodeMap& map, int n) {
        require(size > 0, "gtw_set_data: size is 0");
        map.setData(n, data, size);
    });
}

gtw_status gtw_execute(gtw_camera* camera, const char* name, uint32_t timeout_ms) {
    return guarded([&] {
        require(camera && name, "gtw_execute: camera or name is missing");
        using Clock = std::chrono::steady_clock;
        const auto end = Clock::now() + std::chrono::milliseconds(timeout_ms);
        gtwlib::Module& module = camera->impl.module(splitName(name));
        int n = -1;
        int64_t written = 0;
        {
            const auto f = module.features();
            n = f->find(name);
            written = f->execute(n);
        }
        if (timeout_ms == 0) return;
        // Zwischen den Abfragen ist die Kamera für andere Threads frei.
        while (!module.features()->isDone(n, written)) {
            if (Clock::now() >= end) throw Failure(GTW_ERR_TIMEOUT, std::string(name) + ": command sent but not confirmed in time");
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    });
}

gtw_status gtw_start(gtw_camera* camera, uint32_t buffer_count) {
    return guarded([&] {
        require(camera, "gtw_start: camera is missing");
        camera->impl.stream().start(buffer_count);
    });
}

gtw_status gtw_wait_frame(gtw_camera* camera, uint32_t timeout_ms, gtw_frame** out) {
    if (out) *out = nullptr;
    return guarded([&] {
        require(camera && out, "gtw_wait_frame: camera or out is missing");
        gtwlib::Stream* const stream = camera->impl.openStream();
        if (!stream) throw Failure(GTW_ERR_NOT_RUNNING, "Acquisition is not running");
        *out = stream->wait(timeout_ms);
    });
}

gtw_status gtw_cancel_wait(gtw_camera* camera) {
    return guarded([&] {
        require(camera, "gtw_cancel_wait: camera is missing");
        if (gtwlib::Stream* const stream = camera->impl.openStream()) stream->cancelWait();
    });
}

gtw_status gtw_frame_get_info(const gtw_frame* frame, gtw_frame_info* info) {
    return guarded([&] {
        require(frame && info, "gtw_frame_get_info: frame or info is missing");
        gtw_frame_info result = frame->info;
        deliverStruct(result, info, offsetof(gtw_frame_info, is_incomplete) + sizeof result.is_incomplete);
    });
}

void gtw_frame_release(gtw_frame* frame) {
    if (frame) guarded([&] { frame->stream->release(frame); });
}

gtw_status gtw_stop(gtw_camera* camera) {
    return guarded([&] {
        require(camera, "gtw_stop: camera is missing");
        if (gtwlib::Stream* const stream = camera->impl.openStream()) stream->stop();
    });
}

gtw_status gtw_set_cache(gtw_camera* camera, uint32_t max_age_ms) {
    return guarded([&] {
        require(camera, "gtw_set_cache: camera is missing");
        camera->impl.setCache(max_age_ms);
    });
}

gtw_status gtw_frame_chunk_count(const gtw_frame* frame, size_t* count) {
    return guarded([&] {
        require(frame && count, "gtw_frame_chunk_count: frame or count is missing");
        *count = frame->stream->chunks(*frame).size();
    });
}

gtw_status gtw_frame_chunk_at(const gtw_frame* frame, size_t index, gtw_chunk* chunk) {
    return guarded([&] {
        require(frame && chunk, "gtw_frame_chunk_at: frame or chunk is missing");
        const auto chunks = frame->stream->chunks(*frame);
        if (index >= chunks.size()) throw Failure(GTW_ERR_NOT_FOUND, "gtw_frame_chunk_at: index is too large");
        gtw_chunk result{};
        result.id = chunks[index].id;
        result.data = chunks[index].data;
        result.size = chunks[index].size;
        deliverStruct(result, chunk, offsetof(gtw_chunk, size) + sizeof result.size);
    });
}

namespace {

template <class F>
gtw_status withFrame(const gtw_frame* frame, const char* name, const void* argument, F&& action) {
    return guarded([&] {
        require(frame && name && argument, "frame, name or value is missing");
        frame->stream->withChunks(*frame, [&](gtwlib::NodeMap& map) { action(map, map.find(name)); });
    });
}

}

gtw_status gtw_frame_get_int(const gtw_frame* frame, const char* name, int64_t* value) {
    return withFrame(frame, name, value, [&](gtwlib::NodeMap& map, int n) { *value = map.getInt(n); });
}
gtw_status gtw_frame_get_float(const gtw_frame* frame, const char* name, double* value) {
    return withFrame(frame, name, value, [&](gtwlib::NodeMap& map, int n) { *value = map.getFloat(n); });
}
gtw_status gtw_frame_get_bool(const gtw_frame* frame, const char* name, int32_t* value) {
    return withFrame(frame, name, value, [&](gtwlib::NodeMap& map, int n) { *value = map.getBool(n) ? 1 : 0; });
}
gtw_status gtw_frame_get_string(const gtw_frame* frame, const char* name, char* buffer, size_t* size) {
    return withFrame(frame, name, size, [&](gtwlib::NodeMap& map, int n) { deliverText(map.getString(n), buffer, size); });
}

gtw_status gtw_start_events(gtw_camera* camera) {
    return guarded([&] {
        require(camera, "gtw_start_events: camera is missing");
        camera->impl.events().start();
    });
}

gtw_status gtw_wait_event(gtw_camera* camera, uint32_t timeout_ms, gtw_event* event) {
    return guarded([&] {
        require(camera && event, "gtw_wait_event: camera or event is missing");
        // Vor dem Warten prüfen, sonst ginge ein Event verloren.
        constexpr size_t smallest = offsetof(gtw_event, data) + sizeof(gtw_event::data);
        require(event->struct_size >= smallest, "struct_size is not set");
        gtwlib::CameraEvent e = camera->impl.events().wait(timeout_ms);
        gtw_event result{};
        result.id = e.id;
        result.size = e.data.size();
        std::memcpy(result.data, e.data.data(), std::min(e.data.size(), sizeof result.data));
        const auto map = camera->impl.module(gtwlib::ModuleId::camera).features();
        map->attachEvent(e.id, std::move(e.data));
        try {
            for (const gtwlib::EnumEntry& entry : map->node(map->find("EventSelector")).entries)
                if (static_cast<uint64_t>(entry.value) == result.id) copyField(entry.name, result.name);
        } catch (const Failure&) {
            // Ohne EventSelector bleibt der Name leer.
        }
        deliverStruct(result, event, smallest);
    });
}

gtw_status gtw_stop_events(gtw_camera* camera) {
    return guarded([&] {
        require(camera, "gtw_stop_events: camera is missing");
        camera->impl.events().stop();
    });
}

gtw_status gtw_file_open(gtw_camera* camera, const char* name, gtw_file_mode mode, uint32_t timeout_ms, gtw_file** out) {
    if (out) *out = nullptr;
    return guarded([&] {
        require(camera && name && out, "gtw_file_open: camera, name or out is missing");
        require(mode >= GTW_FILE_READ && mode <= GTW_FILE_READ_WRITE, "gtw_file_open: unknown value for mode");
        *out = new gtw_file{{camera->impl.module(gtwlib::ModuleId::camera), name, static_cast<gtwlib::CameraFile::Mode>(mode), timeout_ms}};
    });
}

gtw_status gtw_file_size(gtw_file* file, uint64_t* size) {
    return guarded([&] {
        require(file && size, "gtw_file_size: file or size is missing");
        *size = file->impl.size();
    });
}

gtw_status gtw_file_read(gtw_file* file, uint64_t offset, void* data, size_t size, size_t* done) {
    if (done) *done = 0;
    return guarded([&] {
        require(file && (data || !size) && done, "gtw_file_read: file, data or done is missing");
        file->impl.read(offset, static_cast<unsigned char*>(data), size, *done);
    });
}

gtw_status gtw_file_write(gtw_file* file, uint64_t offset, const void* data, size_t size, size_t* done) {
    if (done) *done = 0;
    return guarded([&] {
        require(file && (data || !size) && done, "gtw_file_write: file, data or done is missing");
        file->impl.write(offset, static_cast<const unsigned char*>(data), size, *done);
    });
}

gtw_status gtw_file_close(gtw_file* file) {
    if (!file) return GTW_OK;
    const std::unique_ptr<gtw_file> owner(file);
    return guarded([&] { file->impl.close(); });
}

gtw_status gtw_file_delete(gtw_camera* camera, const char* name, uint32_t timeout_ms) {
    return guarded([&] {
        require(camera && name, "gtw_file_delete: camera or name is missing");
        gtwlib::CameraFile::remove(camera->impl.module(gtwlib::ModuleId::camera), name, timeout_ms);
    });
}
