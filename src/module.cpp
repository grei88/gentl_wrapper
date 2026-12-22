/**
 * @file module.cpp
 * @brief Registerzugriff und XML eines Ports.
 */
#include "module.h"

#include "error.h"
#include "fetch.h"
#include "xmlsource.h"

#include <cstring>

namespace gtwlib {

using namespace gentl;

void Module::read(uint64_t address, void* data, size_t size) const {
    size_t done = size;
    check(api, api.GCReadPort(port, address, data, &done), "GCReadPort");
    if (done != size) throw Failure(GTW_ERR_IO, "GCReadPort: read only " + std::to_string(done) + " of " + std::to_string(size) + " bytes");
}

void Module::readPadded(uint64_t address, void* data, size_t size) const {
    size_t done = size;
    check(api, api.GCReadPort(port, address, data, &done), "GCReadPort");
    if (done == 0 && size > 0) throw Failure(GTW_ERR_IO, "GCReadPort: read no data");
    if (done < size) std::memset(static_cast<char*>(data) + done, 0, size - done);
}

void Module::write(uint64_t address, const void* data, size_t size) const {
    size_t done = size;
    const Error rc = api.GCWritePort(port, address, data, &done);
    ++writes;  // auch nach einem Fehler: Der Wert kann angekommen sein
    check(api, rc, "GCWritePort");
    if (done != size) throw Failure(GTW_ERR_IO, "GCWritePort: wrote only " + std::to_string(done) + " of " + std::to_string(size) + " bytes");
}

std::vector<std::string> Module::xmlUrls() const {
    std::vector<std::string> urls;
    std::string url;
    uint32_t count = 0;
    if (api.GCGetNumPortURLs && api.GCGetPortURLInfo && api.GCGetNumPortURLs(port, &count) == errSuccess) {
        for (uint32_t i = 0; i < count; ++i) {
            DataType type = typeUnknown;
            if (fetchText([&](char* b, size_t* n) { return api.GCGetPortURLInfo(port, i, urlUrl, &type, b, n); }, url) == errSuccess && !url.empty())
                urls.push_back(url);
        }
    }
    // Ältere Producer kennen nur die Funktion für eine einzelne URL.
    if (urls.empty() && api.GCGetPortURL) {
        check(api, fetchText([&](char* b, size_t* n) { return api.GCGetPortURL(port, b, n); }, url), "GCGetPortURL");
        if (!url.empty()) urls.push_back(url);
    }
    return urls;
}

std::string Module::xml() {
    const std::lock_guard<std::mutex> lock(mutex);
    return loadedXml();
}

Module::Features Module::features() {
    std::unique_lock<std::mutex> lock(mutex);
    if (!nodeMap) {
        RegisterPort access;
        access.read = [this](uint64_t address, void* data, size_t size) { readPadded(address, data, size); };
        access.write = [this](uint64_t address, const void* data, size_t size) { write(address, data, size); };
        access.readOnly = readOnly;
        access.writes = &writes;
        nodeMap = std::make_unique<NodeMap>(loadedXml(), std::move(access));
        nodeMap->setCache(cacheAge);
    }
    return {std::move(lock), *nodeMap};
}

void Module::setCache(uint32_t maxAgeMs) {
    const std::lock_guard<std::mutex> lock(mutex);
    cacheAge = maxAgeMs;
    if (nodeMap) nodeMap->setCache(maxAgeMs);
}

const std::string& Module::loadedXml() {
    if (xmlText.empty()) xmlText = loadXml(xmlUrls(), [this](uint64_t address, void* data, size_t size) { read(address, data, size); });
    return xmlText;
}

}
