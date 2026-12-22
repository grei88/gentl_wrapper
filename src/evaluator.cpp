/**
 * @file evaluator.cpp
 * @brief Auswertung von Knoten: Zugriffsrechte, Register, Formeln, Grenzen und Schreiben.
 */
#include "evaluator.h"

#include "text.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

namespace gtwlib {
namespace {

constexpr int64_t lowest = std::numeric_limits<int64_t>::min();
constexpr int64_t highest = std::numeric_limits<int64_t>::max();
constexpr double infinity = std::numeric_limits<double>::infinity();
constexpr int64_t maxRegisterLength = 16 << 20;

// Grenzen für Zahlen, die in n Bit passen. 64 Bit ohne Vorzeichen gibt es laut Standard nicht.
IntRange bitRange(int bits, bool isSigned) {
    if (isSigned) return bits >= 64 ? IntRange{lowest, highest, 1} : IntRange{-(int64_t{1} << (bits - 1)), (int64_t{1} << (bits - 1)) - 1, 1};
    return {0, bits >= 63 ? highest : (int64_t{1} << bits) - 1, 1};
}
uint64_t lowMask(int bits) { return bits >= 64 ? ~uint64_t{0} : (uint64_t{1} << bits) - 1; }

uint64_t decode(const std::vector<unsigned char>& bytes, bool bigEndian) {
    uint64_t v = 0;
    for (size_t i = 0; i < bytes.size(); ++i) v = v << 8 | bytes[bigEndian ? i : bytes.size() - 1 - i];
    return v;
}
void encode(uint64_t v, std::vector<unsigned char>& bytes, bool bigEndian) {
    for (size_t i = 0; i < bytes.size(); ++i) bytes[bigEndian ? bytes.size() - 1 - i : i] = static_cast<unsigned char>(v >> (8 * i));
}

}

Node& Evaluator::usable(int index) {
    Node& n = map.at(index);
    if (n.type == NodeType::missing) fail(n, GTW_ERR_INVALID_DATA, "node is missing in the camera XML");
    if (!n.problem.empty()) fail(n, n.type == NodeType::unsupported ? GTW_ERR_UNSUPPORTED : GTW_ERR_INVALID_DATA, n.problem);
    return n;
}

// ---- Zugriffsrechte ----

Access Evaluator::access(int index) {
    const auto it = accessCache.find(index);
    if (it != accessCache.end()) return it->second;
    const BudgetScope scope(budget);
    const Access a = findAccess(usable(index));
    accessCache[index] = a;
    return a;
}

Access Evaluator::findAccess(Node& n) {
    if (n.isImplemented >= 0 && !flag(n.isImplemented)) return Access::notImplemented;
    if (n.isAvailable >= 0 && !flag(n.isAvailable)) return Access::notAvailable;
    bool read = true, write = false;
    const auto inputsReadable = [&] {
        for (const auto& v : n.variables)
            if (!readable(v.node)) return false;
        return true;
    };
    // Übernimmt die Rechte des Ziels. false, wenn es das Ziel an dieser Kamera nicht gibt.
    const auto through = [&](int target) {
        const Access a = access(target);
        read = canRead(a);
        write = canWrite(a);
        return a != Access::notImplemented;
    };
    switch (n.type) {
    case NodeType::category:
    case NodeType::port: break;
    case NodeType::swissKnife:
    case NodeType::intSwissKnife: read = inputsReadable(); break;
    case NodeType::converter:
    case NodeType::intConverter:
        if (!through(n.value.node)) return Access::notImplemented;
        if (!inputsReadable()) return Access::notAvailable;
        break;
    case NodeType::intReg:
    case NodeType::maskedIntReg:
    case NodeType::floatReg:
    case NodeType::stringReg:
    case NodeType::rawRegister: {
        Node& port = usable(n.port);
        const bool onDevice = port.portKind == Node::PortKind::device;
        Chunk data;
        bool ok = onDevice || attached(port, data);
        for (const auto& part : n.address)
            for (const Source* s : {&part.base, &part.offset})
                if (ok && s->kind == Source::Kind::node) ok = readable(s->node);
        if (ok && n.length.kind == Source::Kind::node) ok = readable(n.length.node);
        read = ok && n.readable;
        write = ok && n.writable && onDevice && !map.port.readOnly;
        break;
    }
    default: {
        if (n.index >= 0 && !readable(n.index)) return Access::notAvailable;
        write = true;
        const Source& s = valueSource(n);
        if (s.kind == Source::Kind::node && !through(s.node)) return Access::notImplemented;
        // Eine Auswahl, von der es an dieser Kamera keinen Eintrag gibt, gibt es auch nicht.
        if (!n.entries.empty() && std::none_of(n.entries.begin(), n.entries.end(), [&](const EnumEntry& e) { return e.isImplemented < 0 || flag(e.isImplemented); }))
            return Access::notImplemented;
        for (const auto* list : {&n.copiesBefore, &n.copiesAfter})
            for (const int copy : *list) write = write && canWrite(access(copy));
        if (n.type == NodeType::command) read = false;
    }
    }
    if (n.isLocked >= 0 && flag(n.isLocked)) write = false;
    read = read && n.imposedRead;
    write = write && n.imposedWrite;
    return read ? (write ? Access::readWrite : Access::readOnly) : (write ? Access::writeOnly : Access::notAvailable);
}

// ---- Lesen ----

int64_t Evaluator::getInt(int index) {
    const BudgetScope scope(budget);
    Node& n = usable(index);
    switch (n.type) {
    case NodeType::integer:
    case NodeType::enumeration: {
        const Source& s = valueSource(n);
        return s.kind == Source::Kind::node ? getInt(s.node) : s.constant.i;
    }
    case NodeType::boolean: {
        const Source& s = valueSource(n);
        return (s.kind == Source::Kind::node ? getInt(s.node) : s.constant.i) == n.onValue;
    }
    case NodeType::intReg:
    case NodeType::maskedIntReg: {
        const Mask m = mask(n);
        uint64_t v = decode(readRegister(n, integerLength(n)), n.bigEndian) >> m.shift & lowMask(m.width);
        if (n.isSigned && m.width < 64 && (v >> (m.width - 1) & 1)) v |= ~lowMask(m.width);
        return static_cast<int64_t>(v);
    }
    case NodeType::intSwissKnife: return evalInt(n, n.formula, 0);
    case NodeType::intConverter: return evalInt(n, n.formula, getInt(n.value.node));
    default:
        if (isFloatType(n.type)) return roundToInt(getFloat(index));
        fail(n, GTW_ERR_WRONG_TYPE, "is not a number");
    }
}

double Evaluator::getFloat(int index) {
    const BudgetScope scope(budget);
    Node& n = usable(index);
    switch (n.type) {
    case NodeType::floatNode: {
        const Source& s = valueSource(n);
        return s.kind == Source::Kind::node ? getFloat(s.node) : s.constant.d;
    }
    case NodeType::floatReg: {
        const size_t length = floatLength(n);
        const uint64_t raw = decode(readRegister(n, length), n.bigEndian);
        if (length == 8) {
            double d;
            std::memcpy(&d, &raw, sizeof d);
            return d;
        }
        const auto low = static_cast<uint32_t>(raw);
        float f;
        std::memcpy(&f, &low, sizeof f);
        return static_cast<double>(f);
    }
    case NodeType::swissKnife: return evalFloat(n, n.formula, 0);
    case NodeType::converter: return evalFloat(n, n.formula, getFloat(n.value.node));
    case NodeType::enumeration: {
        const int64_t v = getInt(index);
        for (const EnumEntry& e : n.entries)
            if (e.value == v) return e.numeric;
        return static_cast<double>(v);
    }
    default: return static_cast<double>(getInt(index));
    }
}

std::string Evaluator::getText(Node& n) {
    const BudgetScope scope(budget);
    if (n.type == NodeType::string) return n.value.kind == Source::Kind::node ? getText(usable(n.value.node)) : n.text;
    if (n.type != NodeType::stringReg) fail(n, GTW_ERR_WRONG_TYPE, "is not a string");
    const auto& bytes = readRegister(n, registerLength(n));
    return toUtf8(std::string(bytes.begin(), std::find(bytes.begin(), bytes.end(), 0)));
}

const std::vector<unsigned char>& Evaluator::readRegister(Node& n, size_t length) {
    const uint64_t address = registerAddress(n, length);
    const auto key = std::make_tuple(n.port, address, length);
    const auto it = registers.find(key);
    if (it != registers.end()) return it->second;
    Node& port = usable(n.port);
    std::vector<unsigned char> bytes(length);

    if (port.portKind != Node::PortKind::device) {
        Chunk data;
        if (!attached(port, data)) fail(n, GTW_ERR_NOT_AVAILABLE, "is currently not available");
        // Negative Adressen zählen vom Ende her.
        const uint64_t start = static_cast<int64_t>(address) < 0 ? address + data.size : address;
        if (start > data.size || length > data.size - start) fail(n, GTW_ERR_INVALID_DATA, "is outside the received data");
        std::copy_n(data.data + start, length, bytes.begin());
        return registers[key] = std::move(bytes);
    }

    const RegisterCache::Key cacheKey(address, length);
    const bool cachable = n.cachable && port.cachable;
    if (cachable && !fresh)
        if (const auto* known = map.cache.find(cacheKey, n.pollingTime)) return registers[key] = *known;
    const auto ticket = map.cache.begin();
    map.port.read(address, bytes.data(), length);
    if (cachable) map.cache.store(cacheKey, bytes, ticket);
    return registers[key] = std::move(bytes);
}

void Evaluator::readStart(Node& n, void* data, size_t size) {
    if (usable(n.port).portKind != Node::PortKind::device) fail(n, GTW_ERR_UNSUPPORTED, "is not located in the camera");
    map.port.read(registerAddress(n, registerLength(n)), data, size);
}

bool Evaluator::attached(Node& port, Chunk& data) {
    const auto id = static_cast<uint64_t>(port.portId.kind == Source::Kind::node ? getInt(port.portId.node) : port.portId.constant.i);
    if (port.portKind == Node::PortKind::event) {
        const auto it = map.events.find(id);
        if (it == map.events.end()) return false;
        data = {id, it->second.data(), it->second.size()};
        return true;
    }
    if (!map.chunks) return false;
    for (const Chunk& c : *map.chunks)
        if (c.id == id) {
            data = c;
            return true;
        }
    return false;
}

size_t Evaluator::registerLength(Node& n) {
    const int64_t v = n.length.kind == Source::Kind::node ? getInt(n.length.node) : n.length.constant.i;
    if (v < 1 || v > maxRegisterLength) fail(n, GTW_ERR_INVALID_DATA, "invalid length " + std::to_string(v));
    return static_cast<size_t>(v);
}

uint64_t Evaluator::registerAddress(Node& n, size_t length) {
    uint64_t address = 0;
    const auto value = [&](const Source& s) { return static_cast<uint64_t>(s.kind == Source::Kind::node ? getInt(s.node) : s.constant.i); };
    for (const auto& part : n.address) {
        const uint64_t base = value(part.base);
        address += part.isIndex ? base * (part.offset ? value(part.offset) : static_cast<uint64_t>(length)) : base;
    }
    return address;
}

size_t Evaluator::integerLength(Node& n) {
    const size_t v = registerLength(n);
    if (v > 8) fail(n, GTW_ERR_INVALID_DATA, "integer with more than 8 bytes");
    return v;
}

size_t Evaluator::floatLength(Node& n) {
    const size_t v = registerLength(n);
    if (v != 4 && v != 8) fail(n, GTW_ERR_INVALID_DATA, "floating-point number must have 4 or 8 bytes");
    return v;
}

// Bei BigEndian zählt der Standard die Bits ab dem höchstwertigen.
Evaluator::Mask Evaluator::mask(Node& n) {
    const int bits = static_cast<int>(integerLength(n)) * 8;
    if (n.type == NodeType::intReg) return {0, bits};
    const int low = std::min(n.lsb, n.msb), high = std::max(n.lsb, n.msb);
    if (high >= bits) fail(n, GTW_ERR_INVALID_DATA, "bit is outside the register");
    return {n.bigEndian ? bits - 1 - high : low, high - low + 1};
}

Source& Evaluator::valueSource(Node& n) {
    if (n.index >= 0) {
        const auto it = n.indexed.find(getInt(n.index));
        if (it != n.indexed.end()) return it->second;
    }
    if (!n.value) fail(n, GTW_ERR_NOT_AVAILABLE, "no value for this index");
    return n.value;
}

// ---- Formeln ----

template <class T>
T Evaluator::variable(Node& n, int i, T other) {
    if (i >= static_cast<int>(n.variables.size())) return other;
    const Node::Variable& v = n.variables[static_cast<size_t>(i)];
    constexpr bool isInt = std::is_same<T, int64_t>::value;
    using Member = Node::Variable::Member;
    const bool useInt = isInt || isIntType(usable(v.node).type);
    switch (v.member) {
    case Member::minimum: return useInt ? static_cast<T>(intRange(v.node).min) : static_cast<T>(floatRange(v.node).min);
    case Member::maximum: return useInt ? static_cast<T>(intRange(v.node).max) : static_cast<T>(floatRange(v.node).max);
    case Member::increment: return static_cast<T>(intRange(v.node).inc);
    case Member::entry:
        for (const EnumEntry& e : usable(v.node).entries)
            if (e.name == v.entry) return static_cast<T>(e.value);
        fail(n, GTW_ERR_INVALID_DATA, "entry " + v.entry + " is missing");
    case Member::value: break;
    }
    if constexpr (isInt) return getInt(v.node);
    else return getFloat(v.node);
}

int64_t Evaluator::evalInt(Node& n, const Formula& f, int64_t other, bool* overflow) {
    return f.evalInt([&](int i) { return variable<int64_t>(n, i, other); }, budget, overflow);
}

double Evaluator::evalFloat(Node& n, const Formula& f, double other) {
    return f.evalFloat([&](int i) { return variable<double>(n, i, other); }, budget);
}

// ---- Grenzen ----

// Grenzen, die gerade nicht lesbar sind, entfallen.
template <class FromNode, class FromConstant>
void Evaluator::limit(const Source& s, FromNode&& fromNode, FromConstant&& fromConstant) {
    if (s.kind == Source::Kind::constant) fromConstant(s.constant);
    else if (s.kind == Source::Kind::node && readable(s.node)) fromNode(s.node);
}

IntRange Evaluator::intRange(int index) {
    const BudgetScope scope(budget);
    Node& n = usable(index);
    IntRange r{lowest, highest, 1};
    switch (n.type) {
    case NodeType::integer: {
        const Source& s = valueSource(n);
        if (s.kind == Source::Kind::node) r = intRange(s.node);
        for (const auto* list : {&n.copiesBefore, &n.copiesAfter})
            for (const int copy : *list) {
                const IntRange c = intRange(copy);
                r.min = std::max(r.min, c.min);
                r.max = std::min(r.max, c.max);
            }
        // Angaben am Knoten ersetzen die des Registers.
        limit(n.minimum, [&](int i) { r.min = getInt(i); }, [&](const Number& v) { r.min = v.i; });
        limit(n.maximum, [&](int i) { r.max = getInt(i); }, [&](const Number& v) { r.max = v.i; });
        limit(n.increment, [&](int i) { r.inc = getInt(i); }, [&](const Number& v) { r.inc = v.i; });
        if (r.inc < 1) r.inc = 1;
        return r;
    }
    case NodeType::intReg:
    case NodeType::maskedIntReg: return bitRange(mask(n).width, n.isSigned);
    case NodeType::boolean: return {0, 1, 1};
    case NodeType::enumeration:
        if (!n.entries.empty()) {
            const auto ends = std::minmax_element(n.entries.begin(), n.entries.end(), [](const EnumEntry& a, const EnumEntry& b) { return a.value < b.value; });
            r.min = ends.first->value;
            r.max = ends.second->value;
        }
        return r;
    case NodeType::intConverter: {
        const IntRange raw = intRange(n.value.node);
        bool overflowA = false, overflowB = false;
        const int64_t a = evalInt(n, n.formula, raw.min, &overflowA), b = evalInt(n, n.formula, raw.max, &overflowB);
        // Läuft die Umrechnung einer Grenze über, sagt sie nichts aus.
        if (overflowA || overflowB) return r;
        return {std::min(a, b), std::max(a, b), 1};
    }
    default:
        if (isFloatType(n.type)) {
            const FloatRange f = floatRange(index);
            return {roundToInt(std::ceil(f.min)), roundToInt(std::floor(f.max)), 1};
        }
        return r;
    }
}

FloatRange Evaluator::floatRange(int index) {
    const BudgetScope scope(budget);
    Node& n = usable(index);
    FloatRange r{-infinity, infinity};
    switch (n.type) {
    case NodeType::floatNode: {
        const Source& s = valueSource(n);
        if (s.kind == Source::Kind::node) r = floatRange(s.node);
        limit(n.minimum, [&](int i) { r.min = getFloat(i); }, [&](const Number& v) { r.min = v.d; });
        limit(n.maximum, [&](int i) { r.max = getFloat(i); }, [&](const Number& v) { r.max = v.d; });
        return r;
    }
    case NodeType::converter: {
        const FloatRange raw = floatRange(n.value.node);
        const double a = evalFloat(n, n.formula, raw.min), b = evalFloat(n, n.formula, raw.max);
        if (std::isnan(a) || std::isnan(b)) return r;
        return {std::min(a, b), std::max(a, b)};
    }
    case NodeType::enumeration:
        if (!n.entries.empty()) {
            const auto ends =
                std::minmax_element(n.entries.begin(), n.entries.end(), [](const EnumEntry& a, const EnumEntry& b) { return a.numeric < b.numeric; });
            r = {ends.first->numeric, ends.second->numeric};
        }
        return r;
    default:
        if (isIntType(n.type)) {
            const IntRange i = intRange(index);
            return {i.min == lowest ? -infinity : static_cast<double>(i.min), i.max == highest ? infinity : static_cast<double>(i.max)};
        }
        return r;
    }
}

// ---- Schreiben ----

void Evaluator::setInt(int index, int64_t v) {
    const BudgetScope scope(budget);
    Node& n = usable(index);
    switch (n.type) {
    case NodeType::integer:
        for (const int copy : n.copiesBefore) setInt(copy, v);
        storeInt(n, v);
        for (const int copy : n.copiesAfter) setInt(copy, v);
        break;
    case NodeType::enumeration: storeInt(n, v); break;
    case NodeType::boolean: storeInt(n, v ? n.onValue : n.offValue); break;
    case NodeType::intReg:
    case NodeType::maskedIntReg: writeInteger(n, v); break;
    case NodeType::intConverter: setInt(n.value.node, evalInt(n, n.formulaTo, v)); break;
    case NodeType::intSwissKnife: fail(n, GTW_ERR_ACCESS_DENIED, "is not writable");
    default:
        if (!isFloatType(n.type)) fail(n, GTW_ERR_WRONG_TYPE, "is not a number");
        setFloat(index, static_cast<double>(v));
    }
}

void Evaluator::storeInt(Node& n, int64_t v) {
    Source& s = valueSource(n);
    if (s.kind == Source::Kind::node) return setInt(s.node, v);
    s.constant.i = v;
    s.constant.d = static_cast<double>(v);
    changed();
}

void Evaluator::setFloat(int index, double v) {
    const BudgetScope scope(budget);
    Node& n = usable(index);
    if (std::isnan(v)) fail(n, GTW_ERR_INVALID_VALUE, "value is not a number");
    switch (n.type) {
    case NodeType::floatNode: {
        Source& s = valueSource(n);
        if (s.kind == Source::Kind::node) return setFloat(s.node, v);
        s.constant.d = v;
        s.constant.i = roundToInt(v);
        changed();
        break;
    }
    case NodeType::floatReg: {
        std::vector<unsigned char> bytes(floatLength(n));
        uint64_t raw = 0;
        if (bytes.size() == 8) {
            std::memcpy(&raw, &v, sizeof raw);
        } else {
            if (std::isfinite(v) && std::fabs(v) > static_cast<double>(std::numeric_limits<float>::max()))
                fail(n, GTW_ERR_INVALID_VALUE, "value does not fit into the register");
            const auto f = static_cast<float>(v);
            uint32_t low;
            std::memcpy(&low, &f, sizeof low);
            raw = low;
        }
        encode(raw, bytes, n.bigEndian);
        writeRegister(n, bytes, bytes.size());
        break;
    }
    case NodeType::converter: setFloat(n.value.node, evalFloat(n, n.formulaTo, v)); break;
    case NodeType::swissKnife: fail(n, GTW_ERR_ACCESS_DENIED, "is not writable");
    case NodeType::enumeration: {
        const EnumEntry* best = nullptr;
        for (const EnumEntry& e : n.entries)
            if (entryAvailable(e) && (!best || std::fabs(e.numeric - v) < std::fabs(best->numeric - v))) best = &e;
        if (!best) fail(n, GTW_ERR_NOT_AVAILABLE, "no entry available");
        setInt(index, best->value);
        break;
    }
    default:
        if (!(std::fabs(v) < 9.2e18)) fail(n, GTW_ERR_INVALID_VALUE, "value does not fit into the register");
        setInt(index, roundToInt(v));
    }
}

void Evaluator::setText(Node& n, const std::string& v) {
    const BudgetScope scope(budget);
    if (n.type == NodeType::string) {
        if (n.value.kind == Source::Kind::node) return setText(usable(n.value.node), v);
        n.text = v;
        return;
    }
    if (n.type != NodeType::stringReg) fail(n, GTW_ERR_WRONG_TYPE, "is not a string");
    std::vector<unsigned char> bytes(registerLength(n));
    if (v.size() > bytes.size()) fail(n, GTW_ERR_INVALID_VALUE, "text is longer than " + std::to_string(bytes.size()) + " bytes");
    std::copy(v.begin(), v.end(), bytes.begin());
    writeRegister(n, bytes, bytes.size());
}

void Evaluator::writeInteger(Node& n, int64_t v) {
    const Mask m = mask(n);
    const IntRange r = bitRange(m.width, n.isSigned);
    // Bei 64 Bit ohne Vorzeichen stehen negative Werte für das gesetzte oberste Bit, so wie beim Lesen.
    if (m.width < 64 && (v < r.min || v > r.max)) fail(n, GTW_ERR_INVALID_VALUE, "value " + std::to_string(v) + " does not fit into the register");
    std::vector<unsigned char> bytes(integerLength(n));
    uint64_t raw = 0;
    // Die übrigen Bits des Registers bleiben erhalten, dafür zählt nur der Stand in der Kamera.
    // Lässt es sich nicht lesen, werden sie 0.
    if (map.cache.enabled()) {
        fresh = true;
        registers.clear();
    }
    if (m.width < static_cast<int>(bytes.size()) * 8 && n.readable) raw = decode(readRegister(n, bytes.size()), n.bigEndian);
    raw = (raw & ~(lowMask(m.width) << m.shift)) | (static_cast<uint64_t>(v) & lowMask(m.width)) << m.shift;
    encode(raw, bytes, n.bigEndian);
    writeRegister(n, bytes, bytes.size());
}

void Evaluator::writeRegister(Node& n, const std::vector<unsigned char>& bytes, size_t length) {
    const uint64_t address = registerAddress(n, length);
    changed();
    struct Count {  // auch nach einem Fehler: Der Wert kann angekommen sein
        NodeMap& map;
        ~Count() { map.written(); }
    } count{map};
    map.port.write(address, bytes.data(), bytes.size());
}

void Evaluator::changed() {
    registers.clear();
    accessCache.clear();
}

bool Evaluator::reachesRegister(int index) {
    for (int i = 0; i < 64; ++i) {
        const Node& n = usable(index);
        if (isRegisterType(n.type)) return true;
        if (n.value.kind != Source::Kind::node) return false;
        index = n.value.node;
    }
    return false;
}

}
