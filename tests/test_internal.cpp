/**
 * @file test_internal.cpp
 * @brief Tests ohne Producer: Texte, URLs, XML entpacken, Größe der GenTL-Typen.
 */
#include "check.h"
#include "chunks.h"
#include "error.h"
#include "stream.h"
#include "text.h"
#include "xmlsource.h"

#include <cstring>
#include <filesystem>
#include <fstream>

using namespace gtwlib;

static_assert(sizeof(gentl::Handle) == 8 && sizeof(size_t) == 8, "nur 64 Bit");
static_assert(sizeof(gentl::Error) == 4 && sizeof(gentl::Cmd) == 4 && sizeof(gentl::Bool8) == 1, "Typgrößen nach Standard, Abschnitt 6.2");

namespace {

template <class F>
gtw_status statusOf(F&& f) {
    try {
        f();
        return GTW_OK;
    } catch (const Failure& e) {
        return e.status;
    }
}

void testText() {
    CHECK(toUtf8("abc") == "abc");
    CHECK(toUtf8("\xC3\xBC") == "\xC3\xBC");
    CHECK(toUtf8("\xFC") == "\xC3\xBC");
    CHECK(toUtf8("\xC3") == "\xC3\x83");  // abgeschnittenes UTF-8 gilt als Latin-1
    char out[4];
    copyText("abcdef", out, sizeof out);
    CHECK(!std::strcmp(out, "abc"));
    copyText("ab\xC3\xBC", out, sizeof out);
    CHECK(!std::strcmp(out, "ab"));
    copyText("a\xC3\xBC", out, sizeof out);
    CHECK(!std::strcmp(out, "a\xC3\xBC"));
}

void testUrls() {
    auto u = parseXmlUrl("Local:eco285MVGE_r4_v1.7.2_b3008.xml;10000;515FB");
    CHECK(u.kind == XmlUrl::Kind::local && u.address == 0x10000 && u.length == 0x515FB);
    u = parseXmlUrl("local:///a.zip;F0F00000;3BF?SchemaVersion=1.0.0");
    CHECK(u.kind == XmlUrl::Kind::local && u.address == 0xF0F00000 && u.length == 0x3BF);
    u = parseXmlUrl("local:a.xml;0xFFFFFFFFFFFFFFFF;0x1");
    CHECK(u.kind == XmlUrl::Kind::local && u.address == ~uint64_t{0} && u.length == 1);
    u = parseXmlUrl("local:StreamPort_1.12.0.xml;     138;11D87");
    CHECK(u.kind == XmlUrl::Kind::local && u.address == 0x138 && u.length == 0x11D87);
    for (const char* bad : {"", "local:", "local:a.xml; ;1", "local:a.xml;1 2;1", "local:a.xml", "local:a.xml;10", "local:a.xml;xyz;10", "local:a.xml;10;",
                            "local:a.xml;10000000000000000;1", "http://a/b.xml", "loc"})
        CHECK(parseXmlUrl(bad).kind == XmlUrl::Kind::unsupported);
    u = parseXmlUrl("file:///C|program%20files/a.xml?SchemaVersion=1.0.0");
    CHECK(u.kind == XmlUrl::Kind::file && u.path == "C:/program files/a.xml");
    CHECK(parseXmlUrl("File:///C:/x/a.xml").path == "C:/x/a.xml");
    CHECK(parseXmlUrl("file:///opt/a.xml").path == "/opt/a.xml");
    CHECK(parseXmlUrl("File:unavailable.xml").path == "unavailable.xml");
    CHECK(parseXmlUrl("file:///opt/100%").path == "/opt/100%");
}

const std::string xml = "<?xml version=\"1.0\"?><RegisterDescription ModelName=\"Mock\"></RegisterDescription>";

void le(std::string& s, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) s += static_cast<char>(v >> (8 * i));
}
uint32_t crc32(const std::string& s) {
    uint32_t c = ~0u;
    for (const char ch : s) {
        c ^= static_cast<unsigned char>(ch);
        for (int k = 0; k < 8; ++k) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}
// ZIP mit einer Datei. packed ist der Inhalt im Archiv, method 0 = STORE, 8 = DEFLATE.
std::string zip(const std::string& content, const std::string& packed, uint32_t method) {
    std::string fields;
    le(fields, 20, 2);
    le(fields, 0, 2);
    le(fields, method, 2);
    le(fields, 0, 4);
    le(fields, crc32(content), 4);
    le(fields, static_cast<uint32_t>(packed.size()), 4);
    le(fields, static_cast<uint32_t>(content.size()), 4);
    le(fields, 5, 2);  // Länge des Namens
    le(fields, 0, 2);
    std::string out = "PK\x03\x04" + fields + "a.xml" + packed;
    const auto directory = static_cast<uint32_t>(out.size());
    out += "PK\x01\x02";
    le(out, 20, 2);
    out += fields;
    for (int i = 0; i < 7; ++i) le(out, 0, 2);  // Kommentar, Datenträger, Attribute, Position
    out += "a.xml";
    const auto directorySize = static_cast<uint32_t>(out.size()) - directory;
    out += "PK\x05\x06";
    le(out, 0, 4);
    le(out, 1, 2);
    le(out, 1, 2);
    le(out, directorySize, 4);
    le(out, directory, 4);
    le(out, 0, 2);
    return out;
}

void testUnpack() {
    CHECK(unpackXml(xml) == xml);
    CHECK(unpackXml(xml + std::string(3, '\0')) == xml);
    CHECK(unpackXml(zip(xml, xml, 0)) == xml);
    // xml + 1000 Leerzeichen, gepackt mit Pythons zlib
    const std::string content = xml + std::string(1000, ' ');
    static const unsigned char packed[] = {
#include "deflated.inc"
    };
    const std::string data = zip(content, std::string(reinterpret_cast<const char*>(packed), sizeof packed), 8);
    CHECK(unpackXml(data) == content);
    CHECK(statusOf([&] { unpackXml(data.substr(0, data.size() / 2)); }) == GTW_ERR_INVALID_DATA);
    std::string damaged = data;
    damaged[60] ^= 0x55;
    CHECK(statusOf([&] { unpackXml(damaged); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([&] { unpackXml(zip("hallo", "hallo", 0)); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([&] { unpackXml(""); }) == GTW_ERR_INVALID_DATA);
}

void testLoad() {
    const auto none = [](uint64_t, void*, size_t) { throw Failure(GTW_ERR_IO, "nicht lesbar"); };
    const auto memory = [](uint64_t address, void* data, size_t size) { std::memcpy(data, xml.data() + (address - 0x100), size); };
    char url[64];
    std::snprintf(url, sizeof url, "Local:a.xml;100;%zx", xml.size());
    CHECK(loadXml({"File:unavailable.xml", "http://x/y.xml", url}, memory) == xml);
    // nur in einem Stück lesbar (SVS) oder nur in Blöcken (Gerät mit kleinem Puffer)
    const std::string large = xml + std::string(10000, ' ');
    char largeUrl[64];
    std::snprintf(largeUrl, sizeof largeUrl, "local:b.xml;100;%zx", large.size());
    int reads = 0;
    const auto whole = [&](uint64_t address, void* data, size_t size) {
        ++reads;
        if (address != 0x100 || size != large.size()) throw Failure(GTW_ERR_UNSUPPORTED, "GC_ERR_NOT_IMPLEMENTED");
        std::memcpy(data, large.data(), size);
    };
    CHECK(loadXml({largeUrl}, whole) == large && reads == 1);
    reads = 0;
    const auto blocks = [&](uint64_t address, void* data, size_t size) {
        ++reads;
        if (size > 4096) throw Failure(GTW_ERR_IO, "too large");
        std::memcpy(data, large.data() + (address - 0x100), size);
    };
    CHECK(loadXml({largeUrl}, blocks) == large && reads == 1 + static_cast<int>((large.size() + 4095) / 4096));
    CHECK(statusOf([&] { loadXml({}, none); }) == GTW_ERR_NOT_FOUND);
    CHECK(statusOf([&] { loadXml({url}, none); }) == GTW_ERR_IO);
    CHECK(statusOf([&] { loadXml({"local:a.xml;0;FFFFFFFFFFFF"}, none); }) == GTW_ERR_INVALID_DATA);

    const auto file = std::filesystem::temp_directory_path() / std::filesystem::u8path("gtw test \xC3\xBC.xml");
    std::ofstream(file, std::ios::binary) << xml;
    std::string name = file.generic_u8string();
    for (size_t p; (p = name.find(' ')) != std::string::npos;) name.replace(p, 1, "%20");
    CHECK(loadXml({(name[0] == '/' ? "file://" : "file:///") + name}, none) == xml);
    std::filesystem::remove(file);
}

void testChunks() {
    const unsigned char big[] = {9, 9, 9, 9, 0, 0, 0, 1, 0, 0, 0, 4, 5, 6, 0, 0, 0, 2, 0, 0, 0, 2};
    auto c = splitChunks(big, sizeof big, true);
    CHECK(c.size() == 2 && c[0].id == 1 && c[0].size == 4 && c[0].data == big && c[1].id == 2 && c[1].data[1] == 6);
    CHECK(splitChunks(big, sizeof big, false).empty());
    CHECK(splitChunks(big + 1, sizeof big - 1, true).empty());  // geht nicht auf
    const unsigned char small[] = {7, 1, 0, 0, 0, 1, 0, 0, 0};
    c = splitChunks(small, sizeof small, false);
    CHECK(c.size() == 1 && c[0].id == 1 && c[0].data[0] == 7);
    const std::vector<unsigned char> black(1000);
    CHECK(splitChunks(black.data(), black.size(), true).empty() && splitChunks(nullptr, 0, true).empty());
}

}

/**
 * @brief Führt alle Tests aus.
 * @return 0 bei Erfolg, 1 bei Fehlern
 */
int main() {
    testChunks();
    CHECK(missingFrames(1, 2) == 0 && missingFrames(1, 5) == 3 && missingFrames(0xFFFF, 1) == 0 && missingFrames(0xFFFE, 2) == 2);
    CHECK(missingFrames(0xFFFF, 0x10000) == 0 && missingFrames(500, 1) == 0 && missingFrames(7, 7) == 0);
    testText();
    testUrls();
    testUnpack();
    testLoad();
    return failures ? 1 : 0;
}
