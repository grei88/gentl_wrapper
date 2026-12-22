/**
 * @file test_nodemap.cpp
 * @brief Tests für Formeln und XML-Interpreter mit eigenen XML-Texten und einem Speicher als Kamera.
 */
#include "check.h"
#include "error.h"
#include "nodemap.h"

#include <clocale>
#include <cmath>
#include <cstring>
#include <limits>

using namespace gtwlib;

namespace {

constexpr int64_t lowest = std::numeric_limits<int64_t>::min();
constexpr int64_t highest = std::numeric_limits<int64_t>::max();

template <class F>
gtw_status statusOf(F&& f) {
    try {
        f();
        return GTW_OK;
    } catch (const Failure& e) {
        return e.status;
    }
}

// ---- Formeln, X = 7, Y = -2 ----

Formula::Symbols symbols() {
    Formula::Symbols s;
    s.variable = [](const std::string& n) { return n == "X" ? 0 : n == "Y" ? 1 : n == "BAD" ? 2 : -1; };
    static const std::string twice = "2*X";
    s.expression = [](const std::string& n) { return n == "TWICE" ? &twice : nullptr; };
    return s;
}
int64_t evalInt(const std::string& text) {
    Budget b;
    return Formula::parse(text, symbols()).evalInt([](int i) -> int64_t {
        if (i == 2) throw Failure(GTW_ERR_IO, "darf nicht gelesen werden");
        return i ? -2 : 7;
    }, b);
}
double evalFloat(const std::string& text) {
    Budget b;
    return Formula::parse(text, symbols()).evalFloat([](int i) { return i ? -2.0 : 7.0; }, b);
}
bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

void testFormulas() {
    CHECK(evalInt("1 + 2 * 3") == 7);
    CHECK(evalInt("(1 + 2) * 3") == 9);
    CHECK(evalInt("10 - 3 - 2") == 5);
    CHECK(evalInt("7 / 2") == 3 && evalInt("-7 / 2") == -3 && evalInt("-7 % 3") == -1);
    CHECK(evalInt("2 ** 3 ** 2") == 512 && evalInt("2 ** -1") == 0);
    CHECK(evalInt("0xFF & ~0x0F | 1") == 0xF1);
    CHECK(evalInt("6 ^ 3") == 5);
    CHECK(evalInt("1 << 4 >> 2") == 4 && evalInt("1 << 64") == 0 && evalInt("-8 >> 1") == -4);
    CHECK(evalInt("X = 7") == 1 && evalInt("X <> 7") == 0 && evalInt("X >= 7 && X <= 7") == 1 && evalInt("X < 7 || X > 7") == 0);
    CHECK(evalInt("(X & (1 << 2)) <> 0") == 1);
    CHECK(evalInt("X = 0? 1 : X = 7 ? 2 : 3") == 2);
    CHECK(evalInt("(((X = 0)) ? 0xB25C : (((X = 7)) ? 0xB3D8 : 0xB3E0))") == 0xB3D8);
    CHECK(evalInt("1 ? 5 : BAD") == 5 && evalInt("0 && BAD") == 0 && evalInt("1 || BAD") == 1);  // nur lesen, was nötig ist
    CHECK(evalInt("TWICE + 1") == 15);
    CHECK(evalInt("SGN(Y) + NEG(3) + ABS(Y)") == -2);
    CHECK(evalInt("-X + - -1") == -6);
    CHECK(evalInt("0x8000000000000000 / -1") == lowest);
    CHECK(evalInt("0xFFFFFFFFFFFFFFFF") == -1);
    CHECK(near(evalFloat("7 / 2"), 3.5) && near(evalFloat("2 ** 0.5"), std::sqrt(2.0)));
    CHECK(near(evalFloat("SIN(PI / 2) + COS(0) + LN(E) + LG(1000) + SQRT(16)"), 10));
    CHECK(near(evalFloat("ROUND(2.345, 2)"), 2.35) && near(evalFloat("ROUND(2.5)"), 3) && near(evalFloat("TRUNC(-2.7)"), -2));
    CHECK(near(evalFloat("FLOOR(-2.1) + CEIL(2.1)"), 0) && near(evalFloat("1.5e3 + .5"), 1500.5));
    CHECK(near(evalFloat("(X & 3) + (1 << 2)"), 7) && near(evalFloat("0x10 + 1"), 17));
    for (const char* bad : {"", "1 +", "(1", "1)", "X X", "FOO", "SIN 1", "1 ? 2", "0x", "1..2", "§"}) CHECK(statusOf([&] { evalInt(bad); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([] { evalInt("1 / 0"); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([] { evalInt("5 % (X - 7)"); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([] { evalInt(std::string(100000, '(')); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([] { evalInt(std::string(100000, '-') + "1"); }) == GTW_ERR_INVALID_DATA);

    // Lange Auswahlketten kommen in echten Dateien vor.
    std::string chain;
    for (int i = 0; i < 200; ++i) chain += "(X = " + std::to_string(1000 + i) + ") ? 1 : (";
    chain += "42" + std::string(200, ')');
    CHECK(evalInt(chain) == 42);
}

void testNumbers() {
    Number n;
    CHECK(parseNumber(" 42 ", n) && n.i == 42 && n.whole);
    CHECK(parseNumber("+5", n) && n.i == 5);
    CHECK(parseNumber("-0x10", n) && n.i == -16);
    CHECK(parseNumber("-9223372036854775808", n) && n.i == lowest);
    CHECK(parseNumber("2.5", n) && n.d == 2.5 && !n.whole);
    CHECK(parseNumber("1E6", n) && n.i == 1000000 && n.whole);
    for (const char* bad : {"", " ", "-", "--1", "+-1", "1,5", "0x", "12x", "0x1G"}) CHECK(!parseNumber(bad, n));
    CHECK(formatNumber(0.1) == "0.1" && formatNumber(1234.5) == "1234.5" && formatNumber(900000) == "900000" && formatNumber(0) == "0");
    CHECK(roundToInt(1e300) == highest && roundToInt(-1e300) == lowest && roundToInt(std::nan("")) == 0);
}

// ---- Kamera aus Speicher ----

struct Memory {
    std::vector<unsigned char> bytes = std::vector<unsigned char>(4096);
    int reads = 0;
    bool failWrites = false;
    std::atomic<uint64_t>* writesCounter = nullptr;
    std::function<int64_t()> now;
    std::vector<uint64_t> writes;
    NodeMap map(const std::string& body, bool readOnly = false) {
        RegisterPort p;
        p.read = [this](uint64_t a, void* d, size_t n) {
            ++reads;
            if (a > bytes.size() || n > bytes.size() - a) throw Failure(GTW_ERR_IO, "Adresse");
            std::memcpy(d, bytes.data() + a, n);
        };
        p.write = [this](uint64_t a, const void* d, size_t n) {
            writes.push_back(a);
            if (failWrites) throw Failure(GTW_ERR_IO, "schreiben");
            if (a > bytes.size() || n > bytes.size() - a) throw Failure(GTW_ERR_IO, "Adresse");
            std::memcpy(bytes.data() + a, d, n);
        };
        p.readOnly = readOnly;
        p.writes = writesCounter;
        p.now = now;
        return NodeMap("<?xml version=\"1.0\" encoding=\"utf-8\"?><RegisterDescription xmlns=\"http://www.genicam.org/GenApi/Version_1_1\">" + body +
                           "<Port Name=\"Device\"/></RegisterDescription>",
                       p);
    }
    void put(size_t a, std::initializer_list<int> v) {
        for (const int b : v) bytes[a++] = static_cast<unsigned char>(b);
    }
    bool is(size_t a, std::initializer_list<int> v) const {
        for (const int b : v)
            if (bytes[a++] != b) return false;
        return true;
    }
};

std::string reg(const std::string& tag, const std::string& name, const std::string& address, int length, const std::string& more = "") {
    return "<" + tag + " Name=\"" + name + "\"><Address>" + address + "</Address><Length>" + std::to_string(length) +
           "</Length><AccessMode>RW</AccessMode><pPort>Device</pPort>" + more + "</" + tag + ">";
}
const std::string big = "<Endianess>BigEndian</Endianess>";
const std::string little = "<Endianess>LittleEndian</Endianess>";

void testRegisters() {
    Memory m;
    m.put(0, {0x12, 0x34, 0x56, 0x78});
    m.put(8, {0xFF, 0xFE});
    m.put(16, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF});
    auto map = m.map(reg("IntReg", "Big", "0", 4, big) + reg("IntReg", "Little", "0x0", 4, little) + reg("IntReg", "Signed", "8", 2, big + "<Sign>Signed</Sign>") +
                     reg("IntReg", "Wide", "16", 8, big) + reg("MaskedIntReg", "HighBE", "0", 4, big + "<LSB>15</LSB><MSB>0</MSB>") +
                     reg("MaskedIntReg", "LowLE", "0", 4, little + "<LSB>0</LSB><MSB>7</MSB>") + reg("MaskedIntReg", "BitBE", "0", 4, big + "<Bit>3</Bit>") +
                     reg("MaskedIntReg", "SignedBits", "8", 2, big + "<LSB>15</LSB><MSB>12</MSB><Sign>Signed</Sign>") +
                     reg("MaskedIntReg", "Outside", "0", 2, big + "<Bit>16</Bit>") + reg("IntReg", "TooLong", "0", 9, big));
    const auto get = [&](const char* n) { return map.getInt(map.find(n)); };
    const auto set = [&](const char* n, int64_t v) { map.setInt(map.find(n), v); };
    CHECK(get("Big") == 0x12345678 && get("Little") == 0x78563412 && get("Signed") == -2 && get("Wide") == -1);
    CHECK(get("HighBE") == 0x1234 && get("LowLE") == 0x12 && get("BitBE") == 1 && get("SignedBits") == -2);
    CHECK(statusOf([&] { get("Outside"); }) == GTW_ERR_INVALID_DATA && statusOf([&] { get("TooLong"); }) == GTW_ERR_INVALID_DATA);

    set("HighBE", 0xABCD);  // übrige Bits bleiben
    CHECK(m.is(0, {0xAB, 0xCD, 0x56, 0x78}));
    set("SignedBits", -8);
    CHECK(m.is(8, {0xFF, 0xF8}) && get("SignedBits") == -8);
    set("Little", 1);
    CHECK(m.is(0, {1, 0, 0, 0}));
    const auto r = map.intRange(map.find("Signed"));
    CHECK(r.min == -32768 && r.max == 32767);
    CHECK(map.intRange(map.find("Big")).max == 0xFFFFFFFFll && map.intRange(map.find("Wide")).max == highest);
    CHECK(statusOf([&] { set("Signed", 32768); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { set("Big", -1); }) == GTW_ERR_INVALID_VALUE);
}

void testAddresses() {
    Memory m;
    m.bytes[100 + 2 * 12 + 4] = 9;
    m.bytes[100 + 2 * 8 + 1] = 8;
    auto map = m.map(
        "<Integer Name=\"Base\"><Value>100</Value></Integer><Integer Name=\"Sel\"><Value>2</Value></Integer><Integer Name=\"Step\"><Value>8</Value></Integer>"
        "<Integer Name=\"Len\"><Value>1</Value></Integer>"
        "<IntReg Name=\"A\"><Address>4</Address><pAddress>Base</pAddress><pIndex Offset=\"12\">Sel</pIndex><pLength>Len</pLength><pPort>Device</pPort></IntReg>"
        "<IntReg Name=\"B\"><IntSwissKnife Name=\"x\"><pVariable Name=\"S\">Sel</pVariable><pVariable Name=\"B\">Base</pVariable><Formula>B + S * 8 + 1</Formula></IntSwissKnife>"
        "<Length>1</Length><pPort>Device</pPort></IntReg>"
        "<IntReg Name=\"C\"><Address>1</Address><pAddress>Base</pAddress><pIndex pOffset=\"Step\">Sel</pIndex><Length>1</Length><pPort>Device</pPort></IntReg>"
        "<IntReg Name=\"D\"><Address>117</Address><pIndex>Zero</pIndex><Length>1</Length><pPort>Device</pPort></IntReg><Integer Name=\"Zero\"><Value>0</Value></Integer>");
    for (const char* n : {"B", "C", "D"}) CHECK(map.getInt(map.find(n)) == 8);
    CHECK(map.getInt(map.find("A")) == 9);
    CHECK(map.access(map.find("A")) == Access::readOnly);  // Vorgabe ohne AccessMode
    map.setInt(map.find("Sel"), 0);
    CHECK(map.getInt(map.find("B")) == 0);
}

void testStruct() {
    Memory m;
    m.put(20, {0x80, 0, 0, 0x05});
    auto map = m.map("<Group Comment=\"g\"><StructReg Comment=\"s\"><Address>20</Address><Length>4</Length><AccessMode>RO</AccessMode><pPort>Device</pPort>" + big +
                     "<ToolTip>oben</ToolTip><StructEntry Name=\"S1\"><Bit>0</Bit></StructEntry>"
                     "<StructEntry Name=\"S2\"><ToolTip>eigen</ToolTip><AccessMode>RW</AccessMode><LSB>31</LSB><MSB>28</MSB></StructEntry></StructReg></Group>");
    CHECK(map.getInt(map.find("S1")) == 1 && map.getInt(map.find("S2")) == 5);
    CHECK(map.node(map.find("S1")).toolTip == "oben" && map.node(map.find("S2")).toolTip == "eigen");
    CHECK(map.access(map.find("S1")) == Access::readOnly && map.access(map.find("S2")) == Access::readWrite);
}

void testInteger() {
    Memory m;
    auto map = m.map(
        "<Integer Name=\"Width\"><pValue>WidthReg</pValue><Min>16</Min><pMax>MaxWidth</pMax><Inc>8</Inc></Integer><Integer Name=\"MaxWidth\"><Value>1920</Value></Integer>" +
        reg("IntReg", "WidthReg", "0", 4, big) + reg("IntReg", "R1", "8", 1) + reg("IntReg", "R2", "9", 1) + reg("IntReg", "R3", "10", 2) +
        "<Integer Name=\"Copies\"><pValueCopy>R1</pValueCopy><pValue>R2</pValue><pValueCopy>R3</pValueCopy></Integer>"
        "<Integer Name=\"Mux\"><pIndex>Sel</pIndex><pValueIndexed Index=\"1\">R1</pValueIndexed><ValueIndexed Index=\"2\">77</ValueIndexed><ValueDefault>5</ValueDefault></Integer>"
        "<Integer Name=\"Sel\"><Value>0</Value><pSelected>Mux</pSelected></Integer>"
        "<Integer Name=\"Set\"><Value>1</Value><ValidValueSet>1;2; 4 ;</ValidValueSet></Integer>");
    const int width = map.find("Width");
    map.setInt(width, 640);
    CHECK(m.is(0, {0, 0, 2, 0x80}) && map.getInt(width) == 640 && map.getFloat(width) == 640);
    const auto r = map.intRange(width);
    CHECK(r.min == 16 && r.max == 1920 && r.inc == 8);
    CHECK(statusOf([&] { map.setInt(width, 641); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.setInt(width, 8); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.setInt(width, 1928); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.setFloat(width, 640); }) == GTW_ERR_WRONG_TYPE);
    map.setInt(map.find("MaxWidth"), 2000);
    map.setString(width, "0x7C8");
    CHECK(map.getString(width) == "1992");

    m.writes.clear();
    map.setInt(map.find("Copies"), 200);
    CHECK(m.writes == (std::vector<uint64_t>{8, 9, 10}) && m.is(8, {200, 200, 200, 0}));
    CHECK(map.intRange(map.find("Copies")).max == 255);

    const int mux = map.find("Mux"), sel = map.find("Sel");
    CHECK(map.getInt(mux) == 5);
    map.setInt(sel, 1);
    CHECK(map.getInt(mux) == 200);
    map.setInt(mux, 3);
    CHECK(m.bytes[8] == 3);
    map.setInt(sel, 2);
    CHECK(map.getInt(mux) == 77);
    CHECK(!map.node(sel).selected.empty() && map.node(mux).selected.empty());
    CHECK(statusOf([&] { map.setInt(map.find("Set"), 3); }) == GTW_ERR_INVALID_VALUE);
    map.setInt(map.find("Set"), 4);
}

void testFloat() {
    Memory m;
    m.put(0, {0x3F, 0xC0, 0, 0});  // 1.5
    auto map = m.map(
        reg("FloatReg", "F4", "0", 4, big) + reg("FloatReg", "F8", "8", 8, little) + reg("IntReg", "Raw", "16", 4, big) +
        "<Converter Name=\"Conv\"><pVariable Name=\"BASE\">TimeBase</pVariable><FormulaTo>FROM * 1000 / BASE</FormulaTo><FormulaFrom>TO * BASE / 1000</FormulaFrom><pValue>Raw</pValue></Converter>"
        "<Integer Name=\"TimeBase\"><Value>10</Value></Integer>"
        "<Float Name=\"Exposure\"><pValue>Conv</pValue><Min>0.5</Min><Unit>us</Unit></Float>"
        "<Converter Name=\"Down\"><FormulaTo>100 - FROM</FormulaTo><FormulaFrom>100 - TO</FormulaFrom><pValue>Small</pValue></Converter>" +
        reg("IntReg", "Small", "20", 1) +
        "<IntConverter Name=\"Times10\"><FormulaTo>FROM / 10</FormulaTo><FormulaFrom>TO * 10</FormulaFrom><pValue>Small</pValue></IntConverter>"
        "<IntConverter Name=\"Huge\"><FormulaTo>FROM / 10</FormulaTo><FormulaFrom>TO * 10</FormulaFrom><pValue>TimeBase</pValue></IntConverter>"
        "<SwissKnife Name=\"Mid\"><pVariable Name=\"E.Max\">Small</pVariable><pVariable Name=\"E.Min\">Small</pVariable><Constant Name=\"Two\">2.0</Constant>"
        "<Expression Name=\"Sum\">E.Max + E.Min</Expression><Formula><![CDATA[ Sum / Two ]]></Formula></SwissKnife>"
        "<Float Name=\"Free\"><Value>2.5</Value></Float>");
    CHECK(map.getFloat(map.find("F4")) == 1.5);
    map.setFloat(map.find("F4"), -2);
    CHECK(m.is(0, {0xC0, 0, 0, 0}));
    map.setFloat(map.find("F8"), 0.1);
    CHECK(map.getFloat(map.find("F8")) == 0.1 && map.getString(map.find("F8")) == "0.1");
    CHECK(statusOf([&] { map.setFloat(map.find("F4"), 1e300); }) == GTW_ERR_INVALID_VALUE);

    const int exposure = map.find("Exposure");
    map.setFloat(exposure, 12.34);
    CHECK(m.is(16, {0, 0, 0x04, 0xD2}) && near(map.getFloat(exposure), 12.34));
    const auto r = map.floatRange(exposure);
    CHECK(r.min == 0.5 && near(r.max, 42949672.95));
    CHECK(statusOf([&] { map.setFloat(exposure, 0.4); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.setFloat(exposure, std::nan("")); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.setFloat(exposure, HUGE_VAL); }) == GTW_ERR_INVALID_VALUE);
    map.setString(exposure, "2.5");
    CHECK(map.getString(exposure) == "2.5" && map.node(exposure).unit == "us");

    const auto down = map.floatRange(map.find("Down"));  // fallende Umrechnung
    CHECK(down.min == -155 && down.max == 100);
    map.setInt(map.find("Times10"), 120);
    CHECK(m.bytes[20] == 12 && map.getInt(map.find("Times10")) == 120 && map.intRange(map.find("Times10")).max == 2550);
    CHECK(map.intRange(map.find("Huge")).max == highest && map.intRange(map.find("Huge")).min == lowest);
    CHECK(map.getFloat(map.find("Mid")) == 127.5);
    CHECK(statusOf([&] { map.setFloat(map.find("Mid"), 1); }) == GTW_ERR_ACCESS_DENIED);
    map.setFloat(map.find("Free"), 3.25);
    CHECK(map.getFloat(map.find("Free")) == 3.25);
}

void testEnumBoolText() {
    Memory m;
    auto map = m.map(
        reg("IntReg", "ModeReg", "0", 1) + reg("IntReg", "BoolReg", "1", 1) + reg("StringReg", "Name", "32", 8) + reg("Register", "Blob", "64", 16) +
        "<Enumeration Name=\"Mode\"><EnumEntry Name=\"Off\"><Value>0</Value></EnumEntry><EnumEntry Name=\"On\"><DisplayName>An</DisplayName><Value>0x1</Value><NumericValue>10.5</NumericValue></EnumEntry>"
        "<EnumEntry Name=\"Auto\"><Value>2</Value><pIsImplemented>HasAuto</pIsImplemented></EnumEntry><EnumEntry Name=\"AutoNew\"><Value>2</Value></EnumEntry>"
        "<EnumEntry Name=\"Turbo\"><Value>3</Value><pIsAvailable>HasAuto</pIsAvailable></EnumEntry><pValue>ModeReg</pValue></Enumeration>"
        "<Integer Name=\"HasAuto\"><Value>0</Value></Integer>"
        "<IntSwissKnife Name=\"IsOn\"><pVariable Name=\"M\">Mode</pVariable><pVariable Name=\"M.Entry.On\">Mode</pVariable><Formula>M = M.Entry.On</Formula></IntSwissKnife>"
        "<Float Name=\"ModeFloat\"><pValue>Mode</pValue></Float>"
        "<Boolean Name=\"Flag\"><pValue>BoolReg</pValue><OnValue>5</OnValue><OffValue>3</OffValue></Boolean>"
        "<String Name=\"Note\"><Value> Text </Value></String><String Name=\"Alias\"><pValue>Name</pValue></String>");
    const int mode = map.find("Mode");
    CHECK(map.getString(mode) == "Off");
    map.setString(mode, "On");
    CHECK(m.bytes[0] == 1 && map.getInt(mode) == 1 && map.getInt(map.find("IsOn")) == 1);
    CHECK(map.getFloat(map.find("ModeFloat")) == 10.5);
    map.setFloat(map.find("ModeFloat"), 3.0);  // nächster Eintrag: AutoNew mit 2
    CHECK(m.bytes[0] == 2 && map.getString(mode) == "AutoNew");
    CHECK(statusOf([&] { map.setString(mode, "Turbo"); }) == GTW_ERR_NOT_AVAILABLE);
    CHECK(statusOf([&] { map.setString(mode, "Nix"); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.setInt(mode, 9); }) == GTW_ERR_INVALID_VALUE);
    m.bytes[0] = 9;
    CHECK(statusOf([&] { map.getString(mode); }) == GTW_ERR_INVALID_DATA && map.getInt(mode) == 9);

    const int boolean = map.find("Flag");
    CHECK(!map.getBool(boolean));
    map.setBool(boolean, true);
    CHECK(m.bytes[1] == 5 && map.getString(boolean) == "true");
    map.setString(boolean, "0");
    CHECK(m.bytes[1] == 3);
    CHECK(statusOf([&] { map.setString(boolean, "ja"); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.getInt(boolean); }) == GTW_ERR_WRONG_TYPE);

    const int name = map.find("Name");
    m.put(32, {'a', 0xFC, 0, 'x'});
    CHECK(map.getString(name) == "a\xC3\xBC");
    map.setString(name, "Kamera");
    CHECK(m.is(32, {'K', 'a', 'm', 'e', 'r', 'a', 0, 0}) && map.getString(map.find("Alias")) == "Kamera");
    map.setString(name, "12345678");
    CHECK(map.getString(name) == "12345678");
    CHECK(statusOf([&] { map.setString(name, "123456789"); }) == GTW_ERR_INVALID_VALUE);
    CHECK(map.getString(map.find("Note")) == "Text");

    const int blob = map.find("Blob");
    CHECK(map.dataLength(blob) == 16);
    map.setData(blob, "abc", 3);
    char data[16];
    map.getData(blob, data, 16);
    CHECK(!std::memcmp(data, "abc", 4));
    CHECK(statusOf([&] { map.setData(blob, data, 17); }) == GTW_ERR_INVALID_VALUE);
    CHECK(statusOf([&] { map.getString(blob); }) == GTW_ERR_WRONG_TYPE);
    CHECK(statusOf([&] { map.getData(mode, data, 1); }) == GTW_ERR_WRONG_TYPE);
}

void testAccess() {
    Memory m;
    const std::string body =
        "<Integer Name=\"Flag\"><Value>1</Value></Integer>" + reg("IntReg", "Plain", "0", 4) + reg("IntReg", "Impl", "0", 4, "<pIsImplemented>Flag</pIsImplemented>") +
        reg("IntReg", "Avail", "0", 4, "<pIsAvailable>Flag</pIsAvailable>") + reg("IntReg", "Locked", "0", 4, "<pIsLocked>Flag</pIsLocked>") +
        reg("IntReg", "Imposed", "0", 4, "<ImposedAccessMode>RO</ImposedAccessMode>") +
        "<IntReg Name=\"Wo\"><Address>4</Address><Length>4</Length><AccessMode>WO</AccessMode><pPort>Device</pPort></IntReg>"
        "<Integer Name=\"OnAvail\"><pValue>Avail</pValue></Integer><Integer Name=\"OnImpl\"><pValue>Impl</pValue></Integer>"
        "<Enumeration Name=\"Choice\"><EnumEntry Name=\"E\"><pIsImplemented>Flag</pIsImplemented><Value>0</Value></EnumEntry><pValue>Plain</pValue></Enumeration><IntSwissKnife Name=\"Calc\"><pVariable Name=\"A\">Avail</pVariable><Formula>A</Formula></IntSwissKnife>"
        "<IntReg Name=\"Chunk\"><Address>0</Address><Length>4</Length><pPort>ChunkPort</pPort></IntReg><Port Name=\"ChunkPort\"><ChunkID>1</ChunkID></Port>"
        "<MaskedIntReg Name=\"WoBits\"><Address>8</Address><Length>1</Length><AccessMode>WO</AccessMode><pPort>Device</pPort><Bit>1</Bit></MaskedIntReg>";
    auto map = m.map(body);
    const auto a = [&](const char* n) { return map.access(map.find(n)); };
    CHECK(a("Plain") == Access::readWrite && a("Impl") == Access::readWrite && a("Avail") == Access::readWrite && a("Locked") == Access::readOnly);
    CHECK(a("Imposed") == Access::readOnly && a("Wo") == Access::writeOnly && a("OnAvail") == Access::readWrite && a("Calc") == Access::readOnly);
    CHECK(a("Chunk") == Access::notAvailable);
    CHECK(statusOf([&] { map.getInt(map.find("Wo")); }) == GTW_ERR_ACCESS_DENIED);
    CHECK(statusOf([&] { map.setInt(map.find("Locked"), 1); }) == GTW_ERR_ACCESS_DENIED);
    m.bytes[8] = 0xFF;
    m.reads = 0;
    map.setInt(map.find("WoBits"), 1);
    CHECK(m.bytes[8] == 2 && m.reads == 0);  // nicht lesbares Register wird auch nicht gelesen
    map.setInt(map.find("Flag"), 0);
    CHECK(a("Impl") == Access::notImplemented && a("Avail") == Access::notAvailable && a("Locked") == Access::readWrite);
    CHECK(a("OnImpl") == Access::notImplemented && a("Choice") == Access::notImplemented);
    CHECK(a("OnAvail") == Access::notAvailable && a("Calc") == Access::notAvailable);
    CHECK(statusOf([&] { map.getInt(map.find("Impl")); }) == GTW_ERR_NOT_AVAILABLE);

    auto readOnly = m.map(body, true);
    CHECK(readOnly.access(readOnly.find("Plain")) == Access::readOnly && readOnly.access(readOnly.find("Flag")) == Access::readWrite);
}

void testCommand() {
    Memory m;
    auto map = m.map(reg("IntReg", "CmdReg", "0", 4, big) + "<Command Name=\"Go\"><pValue>CmdReg</pValue><CommandValue>3</CommandValue></Command>"
                     "<Command Name=\"Local\"><pValue>Var</pValue><CommandValue>0</CommandValue></Command><Integer Name=\"Var\"><Value>0</Value></Integer>"
                     "<Command Name=\"Indirect\"><pValue>CmdReg</pValue><pCommandValue>Var</pCommandValue></Command>");
    const int go = map.find("Go");
    CHECK(map.access(go) == Access::writeOnly);
    const int64_t v = map.execute(go);
    CHECK(v == 3 && m.is(0, {0, 0, 0, 3}) && !map.isDone(go, v));
    m.bytes[3] = 0;
    CHECK(map.isDone(go, v));
    CHECK(map.isDone(map.find("Local"), map.execute(map.find("Local"))));  // ohne Register sofort fertig
    map.setInt(map.find("Var"), 7);
    map.execute(map.find("Indirect"));
    CHECK(m.bytes[3] == 7);
    CHECK(statusOf([&] { map.getString(go); }) == GTW_ERR_WRONG_TYPE && statusOf([&] { map.execute(map.find("Var")); }) == GTW_ERR_WRONG_TYPE);
}

void testCache() {
    Memory m;
    int64_t time = 0;
    std::atomic<uint64_t> writes{0};
    m.writesCounter = &writes;
    m.now = [&] { return time; };
    auto map = m.map(
        reg("IntReg", "A", "0", 4) + reg("IntReg", "Live", "4", 4, "<Cachable>NoCache</Cachable>") + reg("IntReg", "Poll", "8", 4, "<PollingTime>50</PollingTime>") +
        reg("MaskedIntReg", "Bits", "12", 1, "<LSB>0</LSB><MSB>3</MSB>") + reg("IntReg", "Byte", "12", 1) + reg("IntReg", "CmdReg", "16", 4) +
        "<Command Name=\"Go\"><pValue>CmdReg</pValue><CommandValue>1</CommandValue></Command><Integer Name=\"Sel\"><Value>0</Value></Integer>"
        "<IntReg Name=\"Array\"><Address>100</Address><pIndex>Sel</pIndex><Length>1</Length><AccessMode>RW</AccessMode><pPort>Device</pPort></IntReg>"
        "<IntReg Name=\"Volatile\"><Address>0</Address><Length>4</Length><pPort>LivePort</pPort></IntReg><Port Name=\"LivePort\"><Cachable>NoCache</Cachable></Port>");
    const auto get = [&](const char* n) { return map.getInt(map.find(n)); };
    const auto reads = [&](const char* n) {
        m.reads = 0;
        get(n);
        return m.reads;
    };

    // Ausgeschaltet: immer frisch
    get("A");
    m.bytes[0] = 1;
    CHECK(get("A") == 1);

    map.setCache(1000);
    CHECK(get("A") == 1);
    m.bytes[0] = 2;  // die Kamera ändert den Wert selbst
    CHECK(get("A") == 1 && reads("A") == 0);
    time = 999;
    CHECK(get("A") == 1);
    time = 1000;
    CHECK(get("A") == 2);  // Höchstalter erreicht
    CHECK(reads("Live") == 1 && reads("Live") == 1 && reads("Volatile") == 1 && reads("Volatile") == 1);
    get("Poll");
    time += 49;
    CHECK(reads("Poll") == 0);
    time += 1;
    CHECK(reads("Poll") == 1);

    // Jeder Schreibzugriff verwirft alles, auch von einem anderen Modul oder über gtw_write
    get("A");
    map.setInt(map.find("Live"), 5);
    CHECK(reads("A") == 1 && reads("A") == 0);
    ++writes;
    CHECK(reads("A") == 1);
    map.setCache(1000);
    CHECK(reads("A") == 1);

    // Teilregister: Die übrigen Bits kommen beim Schreiben aus der Kamera, nicht aus dem Cache
    m.bytes[12] = 0x10;
    CHECK(get("Byte") == 0x10);
    m.bytes[12] = 0x70;
    map.setInt(map.find("Bits"), 3);
    CHECK(m.bytes[12] == 0x73);

    // Auswahl ohne Register: andere Adresse, anderer Eintrag
    m.bytes[100] = 10;
    m.bytes[101] = 11;
    CHECK(get("Array") == 10);
    map.setInt(map.find("Sel"), 1);
    CHECK(get("Array") == 11);
    map.setInt(map.find("Sel"), 0);
    CHECK(reads("Array") == 0 && get("Array") == 10);

    // Befehle: Das Ende wird an der Kamera geprüft, danach ist alles neu zu lesen
    const int go = map.find("Go");
    const int64_t v = map.execute(go);
    get("CmdReg");
    get("A");
    CHECK(!map.isDone(go, v));
    m.bytes[16] = 0;
    CHECK(map.isDone(go, v) && reads("A") == 1);

    // Auch ein gescheiterter Schreibzugriff verwirft, ein gescheiterter Lesezugriff hinterlässt nichts
    get("A");
    m.failWrites = true;
    CHECK(statusOf([&] { map.setInt(map.find("Live"), 1); }) == GTW_ERR_IO && reads("A") == 1);
    m.failWrites = false;

    map.setCache(RegisterCache::unlimited);
    get("A");
    time += int64_t{1} << 40;
    CHECK(reads("A") == 0);
    map.setCache(0);
    CHECK(reads("A") == 1 && reads("A") == 1);
}

void testBrokenXml() {
    Memory m;
    auto map = m.map(
        "<Category Name=\"Root\"><pFeature>Cat</pFeature><pFeature>Good</pFeature><pFeature>Missing</pFeature></Category>"
        "<Category Name=\"Cat\"><pFeature>Loop</pFeature><pFeature>Root</pFeature><pFeature>Good</pFeature><pFeature>Alien</pFeature></Category>"
        "<Integer Name=\"Good\"><Value>1</Value></Integer><Integer Name=\"Loop\"><pValue>Loop2</pValue></Integer><Integer Name=\"Loop2\"><pValue>Loop</pValue></Integer>"
        "<Integer Name=\"Dangling\"><pValue>Nowhere</pValue></Integer><Integer Name=\"Empty\"/><AdvFeatureLock Name=\"Alien\"/>"
        "<Integer Name=\"Strange\"><Value>1</Value><Neu>1</Neu></Integer><IntSwissKnife Name=\"BadFormula\"><Formula>1 +</Formula></IntSwissKnife>"
        "<IntReg Name=\"NoPort\"><Address>0</Address><Length>4</Length></IntReg>");
    CHECK(map.features().size() == 3);  // Loop, Good, Alien, jedes nur einmal
    CHECK(map.node(map.features()[1].node).name == "Good" && map.node(map.features()[1].category).name == "Cat");
    CHECK(map.categories().size() == 1 && map.node(map.categories()[0].node).name == "Cat" && map.categories()[0].parent == -1);
    auto tree = m.map(
        "<Category Name=\"Root\"><pFeature>A</pFeature><pFeature>C</pFeature></Category><Category Name=\"A\"><pFeature>B</pFeature></Category>"
        "<Category Name=\"B\"><pFeature>A</pFeature><pFeature>C</pFeature></Category><Category Name=\"C\"/>");
    CHECK(tree.categories().size() == 3 && tree.node(tree.categories()[1].node).name == "B" && tree.categories()[1].parent == tree.categories()[0].node);
    CHECK(tree.node(tree.categories()[2].node).name == "C" && tree.categories()[2].parent == tree.categories()[1].node);  // nur an der ersten Stelle
    CHECK(map.getInt(map.find("Good")) == 1);
    for (const char* n : {"Loop", "Dangling", "Empty", "BadFormula", "NoPort"}) CHECK(statusOf([&] { map.getInt(map.find(n)); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([&] { map.access(map.find("Loop")); }) == GTW_ERR_INVALID_DATA);
    CHECK(statusOf([&] { map.access(map.find("Alien")); }) == GTW_ERR_UNSUPPORTED);
    CHECK(statusOf([&] { map.find("Missing"); }) == GTW_ERR_NOT_FOUND && statusOf([&] { map.find("Unbekannt"); }) == GTW_ERR_NOT_FOUND);
    CHECK(statusOf([&] { m.map("<Integer Name=\"x\">"); }) == GTW_ERR_INVALID_DATA);

    // Jede Stufe verwendet die vorige zweimal. Ohne Grenze wären das 2^60 Schritte.
    std::string bomb = "<Integer Name=\"S0\"><Value>1</Value></Integer>";
    for (int i = 1; i <= 60; ++i) {
        const std::string p = "S" + std::to_string(i - 1);
        bomb += "<IntSwissKnife Name=\"S" + std::to_string(i) + "\"><pVariable Name=\"A\">" + p + "</pVariable><Formula>A + A</Formula></IntSwissKnife>";
    }
    auto deep = m.map(bomb);
    CHECK(statusOf([&] { deep.getInt(deep.find("S60")); }) == GTW_ERR_INVALID_DATA);
    CHECK(deep.getInt(deep.find("S10")) == 1024);
}

}

/**
 * @brief Führt alle Tests aus.
 * @return 0 bei Erfolg, 1 bei Fehlern
 */
int main() {
    // Programme mit deutscher Ländereinstellung: Das Komma darf nicht zum Dezimalzeichen werden.
    if (!std::setlocale(LC_ALL, "de_DE.UTF-8")) std::setlocale(LC_ALL, "German");
    testFormulas();
    testNumbers();
    testRegisters();
    testAddresses();
    testStruct();
    testInteger();
    testFloat();
    testEnumBoolText();
    testAccess();
    testCommand();
    testCache();
    testBrokenXml();
    return failures ? 1 : 0;
}
