/**
 * @file xmlsource.cpp
 * @brief URLs der XML zerlegen und die XML laden und entpacken.
 */
#include "xmlsource.h"

#include "error.h"
#include "text.h"
#include "unzip.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

namespace gtwlib {
namespace {

// Größe und Adresse kommen aus dem Gerät, deshalb begrenzen.
constexpr uint64_t maxXmlSize = 64u << 20;
constexpr size_t readBlock = 4096;

bool startsWithNoCase(const std::string& s, const char* prefix) {
    size_t i = 0;
    for (; prefix[i]; ++i)
        if (i >= s.size() || std::tolower(static_cast<unsigned char>(s[i])) != prefix[i]) return false;
    return true;
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parseHex(std::string s, uint64_t& value) {
    // Vimba X füllt die Adresse mit Leerzeichen auf.
    while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    if (startsWithNoCase(s, "0x")) s.erase(0, 2);
    if (s.empty() || s.size() > 16) return false;
    value = 0;
    for (const char c : s) {
        const int d = hexDigit(c);
        if (d < 0) return false;
        value = value << 4 | static_cast<uint64_t>(d);
    }
    return true;
}

std::string decodePercent(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && hexDigit(s[i + 1]) >= 0 && hexDigit(s[i + 2]) >= 0) {
            out += static_cast<char>(hexDigit(s[i + 1]) * 16 + hexDigit(s[i + 2]));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

constexpr char xmlMark[] = "<RegisterDescription";

std::string unzipXml(const std::string& data) {
    size_t size = 0;
    int broken = 0;
    const std::unique_ptr<char, decltype(&gtw_unzip_free)> xml(
        gtw_unzip_find(data.data(), data.size(), xmlMark, static_cast<size_t>(maxXmlSize), &size, &broken), gtw_unzip_free);
    if (!xml) throw Failure(GTW_ERR_INVALID_DATA, broken ? "ZIP file with the camera XML is corrupt" : "ZIP file contains no camera XML");
    return std::string(xml.get(), size);
}

std::string readFile(const std::string& utf8) {
    const auto path = std::filesystem::u8path(utf8);
    // Ohne Verzeichnis ist laut Standard offen, wo die Datei liegt. Nicht zufällig im Arbeitsverzeichnis suchen.
    if (!path.is_absolute()) throw Failure(GTW_ERR_NOT_FOUND, "file name without a full path");
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) throw Failure(GTW_ERR_NOT_FOUND, "file not found");
    if (size > maxXmlSize) throw Failure(GTW_ERR_INVALID_DATA, "file too large");
    std::ifstream in(path, std::ios::binary);
    std::string data{std::istreambuf_iterator<char>(in), {}};
    if (!in || data.size() != size) throw Failure(GTW_ERR_IO, "file not readable");
    return data;
}

}

XmlUrl parseXmlUrl(const std::string& url) {
    XmlUrl result;
    std::string rest = url.substr(0, url.find('?'));
    if (startsWithNoCase(rest, "local:")) {
        const size_t second = rest.rfind(';');
        const size_t first = second == std::string::npos || second == 0 ? std::string::npos : rest.rfind(';', second - 1);
        if (first == std::string::npos) return result;
        if (!parseHex(rest.substr(first + 1, second - first - 1), result.address) || !parseHex(rest.substr(second + 1), result.length)) return result;
        result.kind = XmlUrl::Kind::local;
    } else if (startsWithNoCase(rest, "file:")) {
        rest.erase(0, 5);
        if (startsWithNoCase(rest, "///")) rest.erase(0, 2);  // ein / bleibt: absoluter Pfad unter Linux
        rest = decodePercent(rest);
        // "/C:/..." oder "/C|/..." nach der Schreibweise von Windows
        if (rest.size() > 2 && rest[0] == '/' && std::isalpha(static_cast<unsigned char>(rest[1])) && (rest[2] == ':' || rest[2] == '|')) rest.erase(0, 1);
        if (rest.size() > 1 && std::isalpha(static_cast<unsigned char>(rest[0])) && rest[1] == '|') rest[1] = ':';
        // Das Beispiel im Standard lässt den Schrägstrich hinter dem Laufwerk weg.
        if (rest.size() > 2 && rest[1] == ':' && rest[2] != '/' && rest[2] != '\\') rest.insert(2, "/");
        result.path = toUtf8(rest);
        result.kind = XmlUrl::Kind::file;
    }
    return result;
}

std::string unpackXml(std::string data) {
    if (data.compare(0, 4, "PK\x03\x04") == 0) data = unzipXml(data);
    // Manche Geräte füllen den Speicherbereich hinter der Datei mit Nullen auf.
    while (!data.empty() && data.back() == '\0') data.pop_back();
    if (data.find(xmlMark) == std::string::npos) throw Failure(GTW_ERR_INVALID_DATA, "not a GenICam XML");
    return data;
}

std::string loadXml(const std::vector<std::string>& urls, const ReadMemory& read) {
    std::string problems;
    gtw_status status = GTW_ERR_NOT_FOUND;
    for (const auto& text : urls) {
        try {
            const XmlUrl url = parseXmlUrl(text);
            std::string data;
            if (url.kind == XmlUrl::Kind::file) {
                data = readFile(url.path);
            } else if (url.kind == XmlUrl::Kind::local) {
                if (url.length == 0 || url.length > maxXmlSize) throw Failure(GTW_ERR_INVALID_DATA, "invalid length");
                data.resize(static_cast<size_t>(url.length));
                // Der SVS-Producer liefert die XML der Module System bis Device nur in einem Stück,
                // manche Geräte nur in kleinen Blöcken. Deshalb erst alles, dann blockweise.
                try {
                    read(url.address, data.data(), data.size());
                } catch (const Failure&) {
                    if (data.size() <= readBlock) throw;
                    for (size_t pos = 0; pos < data.size(); pos += readBlock)
                        read(url.address + pos, data.data() + pos, std::min(readBlock, data.size() - pos));
                }
            } else {
                throw Failure(GTW_ERR_UNSUPPORTED, "URL is not supported");
            }
            return unpackXml(std::move(data));
        } catch (const Failure& e) {
            if (problems.empty()) status = e.status;
            problems += "\n  " + toUtf8(text) + ": " + e.what();
        }
    }
    throw Failure(status, "No XML loaded." + (urls.empty() ? std::string(" The producer provides no URL.") : problems));
}

}
