/**
 * @file camerafile.cpp
 * @brief Dateien in der Kamera, Umsetzung von camerafile.h.
 */
#include "camerafile.h"

#include "error.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>

namespace gtwlib {
namespace {

bool usable(NodeMap& map, const char* feature) {
    try {
        return canRead(map.access(map.find(feature)));
    } catch (const Failure& e) {
        if (e.status == GTW_ERR_IO) throw;
        return false;
    }
}

// Führt eine Operation aus, wartet auf ihr Ende und prüft das Ergebnis. Die Features bleiben dabei gesperrt, weil die
// Auswahl von Datei und Operation sonst von einem anderen Thread geändert werden könnte.
void operate(NodeMap& map, const std::string& file, const char* operation, uint32_t timeoutMs) {
    using Clock = std::chrono::steady_clock;
    map.setString(map.find("FileOperationSelector"), operation);
    const int command = map.find("FileOperationExecute");
    const auto end = Clock::now() + std::chrono::milliseconds(timeoutMs);
    const int64_t written = map.execute(command);
    while (!map.isDone(command, written)) {
        if (Clock::now() >= end) throw Failure(GTW_ERR_TIMEOUT, file + ": " + operation + " did not finish in time");
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (!usable(map, "FileOperationStatus")) return;
    const std::string status = map.getString(map.find("FileOperationStatus"));
    if (status != "Success") throw Failure(GTW_ERR_FILE, file + ": the camera answered " + operation + " with status " + status);
}

struct Transfer {
    NodeMap& map;
    const int buffer, offset, length;
    size_t block;
    explicit Transfer(NodeMap& m)
        : map(m), buffer(m.find("FileAccessBuffer")), offset(m.find("FileAccessOffset")), length(m.find("FileAccessLength")), block(m.dataLength(buffer)) {
        const IntRange r = m.intRange(length);
        if (r.max > 0) block = static_cast<size_t>(std::min<uint64_t>(block, static_cast<uint64_t>(r.max)));
        if (r.inc > 1) block -= block % static_cast<size_t>(r.inc);
        if (block == 0) throw Failure(GTW_ERR_INVALID_DATA, "FileAccessBuffer is empty");
    }
    void place(uint64_t at, size_t size) {
        map.setInt(offset, static_cast<int64_t>(at));
        map.setInt(length, static_cast<int64_t>(size));
    }
    // Zahl der Byte, die die Kamera übertragen hat
    size_t result(size_t requested) {
        if (!usable(map, "FileOperationResult")) return requested;
        const int64_t n = map.getInt(map.find("FileOperationResult"));
        return n < 0 ? 0 : static_cast<size_t>(std::min<uint64_t>(static_cast<uint64_t>(n), requested));
    }
};

// Register werden in Schritten von 4 Byte übertragen.
size_t padded(size_t size) { return (size + 3) / 4 * 4; }

}

CameraFile::CameraFile(Module& c, const std::string& n, Mode mode, uint32_t t) : camera(c), name(n), timeoutMs(t) {
    const auto map = camera.features();
    map->setString(map->find("FileSelector"), name);
    map->setString(map->find("FileOpenMode"), mode == Mode::read ? "Read" : mode == Mode::write ? "Write" : "ReadWrite");
    operate(map.map, name, "Open", timeoutMs);
}

void CameraFile::close() {
    const auto map = camera.features();
    map->setString(map->find("FileSelector"), name);
    operate(map.map, name, "Close", timeoutMs);
}

uint64_t CameraFile::size() {
    const auto map = camera.features();
    map->setString(map->find("FileSelector"), name);
    const int64_t n = map->getInt(map->find("FileSize"));
    return n < 0 ? 0 : static_cast<uint64_t>(n);
}

void CameraFile::read(uint64_t offset, unsigned char* data, size_t size, size_t& done) {
    done = 0;
    while (done < size) {
        // Zwischen den Blöcken ist die Kamera für andere Threads frei.
        const auto map = camera.features();
        map->setString(map->find("FileSelector"), name);
        Transfer transfer(map.map);
        const size_t block = std::min(transfer.block, size - done);
        transfer.place(offset + done, block);
        operate(map.map, name, "Read", timeoutMs);
        const size_t n = transfer.result(block);
        if (n == 0) break;
        std::vector<unsigned char> bytes(std::min(padded(n), map->dataLength(transfer.buffer)));
        map->getStart(transfer.buffer, bytes.data(), bytes.size());
        std::copy_n(bytes.begin(), n, data + done);
        done += n;
        if (n < block) break;
    }
}

void CameraFile::write(uint64_t offset, const unsigned char* data, size_t size, size_t& done) {
    done = 0;
    while (done < size) {
        const auto map = camera.features();
        map->setString(map->find("FileSelector"), name);
        Transfer transfer(map.map);
        const size_t block = std::min(transfer.block, size - done);
        std::vector<unsigned char> bytes(std::min(padded(block), map->dataLength(transfer.buffer)));
        std::copy_n(data + done, block, bytes.begin());
        transfer.place(offset + done, block);
        map->setData(transfer.buffer, bytes.data(), bytes.size());
        operate(map.map, name, "Write", timeoutMs);
        const size_t n = transfer.result(block);
        done += n;
        if (n < block) throw Failure(GTW_ERR_FILE, name + ": the camera accepted only " + std::to_string(n) + " of " + std::to_string(block) + " bytes");
    }
}

void CameraFile::remove(Module& camera, const std::string& name, uint32_t timeoutMs) {
    const auto map = camera.features();
    map->setString(map->find("FileSelector"), name);
    operate(map.map, name, "Delete", timeoutMs);
}

}
