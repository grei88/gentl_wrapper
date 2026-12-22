/**
 * @file nodemap.cpp
 * @brief Öffentliche Funktionen der NodeMap mit Prüfung von Typ, Zugriffsrecht und Grenzen.
 */
#include "nodemap.h"

#include "error.h"
#include "evaluator.h"
#include "nodeparser.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <set>

namespace gtwlib {
namespace {

int64_t steadyMilliseconds() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

const char* accessText(Access a) {
    switch (a) {
    case Access::notImplemented: return "does not exist on this camera";
    case Access::notAvailable: return "is currently not available";
    case Access::writeOnly: return "is not readable";
    default: return "is currently not writable";
    }
}

void requireRead(Evaluator& e, const Node& n, int index) {
    const Access a = e.access(index);
    if (!canRead(a)) e.fail(n, a == Access::writeOnly ? GTW_ERR_ACCESS_DENIED : GTW_ERR_NOT_AVAILABLE, accessText(a));
}

void requireWrite(Evaluator& e, const Node& n, int index) {
    const Access a = e.access(index);
    if (!canWrite(a)) e.fail(n, a == Access::readOnly ? GTW_ERR_ACCESS_DENIED : GTW_ERR_NOT_AVAILABLE, accessText(a));
}

const EnumEntry* entryFor(Evaluator& e, const Node& n, int64_t value) {
    const EnumEntry* first = nullptr;
    for (const EnumEntry& entry : n.entries) {
        if (entry.value != value) continue;
        if (!first) first = &entry;
        if (e.entryAvailable(entry)) return &entry;  // bei mehreren Namen für einen Wert gilt der verfügbare
    }
    return first;
}

}

NodeMap::NodeMap(const std::string& xml, RegisterPort p)
    : port(std::move(p)), writes(port.writes ? port.writes : &ownWrites), cache(*writes, port.now ? port.now : steadyMilliseconds) {
    parseNodes(xml, nodes, names);
    collectFeatures();
}

// Features in der Reihenfolge des Kategorienbaums. Jedes zählt nur einmal, auch wenn es mehrfach einsortiert ist.
void NodeMap::collectFeatures() {
    const auto root = names.find("Root");
    if (root == names.end()) return;
    std::set<int> seen{root->second};
    std::vector<std::pair<int, size_t>> stack{{root->second, 0}};
    while (!stack.empty()) {
        const int category = stack.back().first;
        const auto& children = node(category).features;
        if (stack.back().second >= children.size()) {
            stack.pop_back();
            continue;
        }
        const int child = children[stack.back().second++];
        if (!seen.insert(child).second) continue;
        if (node(child).type == NodeType::category) {
            categoryList.push_back({child, category == root->second ? -1 : category});
            stack.emplace_back(child, 0);
        } else if (node(child).type != NodeType::missing) featureList.push_back({child, category});
    }
}

int NodeMap::find(const std::string& name) const {
    const auto it = names.find(name);
    if (it == names.end() || node(it->second).type == NodeType::missing) throw Failure(GTW_ERR_NOT_FOUND, "Feature does not exist: " + name);
    return it->second;
}

int NodeMap::categoryOf(int n) const {
    for (const Feature& f : featureList)
        if (f.node == n) return f.category;
    return -1;
}

Access NodeMap::access(int n) { return Evaluator(*this).access(n); }
IntRange NodeMap::intRange(int n) { return Evaluator(*this).intRange(n); }
FloatRange NodeMap::floatRange(int n) { return Evaluator(*this).floatRange(n); }
bool NodeMap::entryAvailable(const EnumEntry& entry) { return Evaluator(*this).entryAvailable(entry); }

int64_t NodeMap::getInt(int n) {
    Evaluator e(*this);
    const Node& f = e.usable(n);
    if (!isIntType(f.type) || f.type == NodeType::boolean) e.fail(f, GTW_ERR_WRONG_TYPE, "is not an integer");
    requireRead(e, f, n);
    return e.getInt(n);
}

double NodeMap::getFloat(int n) {
    Evaluator e(*this);
    const Node& f = e.usable(n);
    if (!isFloatType(f.type) && (!isIntType(f.type) || f.type == NodeType::boolean)) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a number");
    requireRead(e, f, n);
    return e.getFloat(n);
}

bool NodeMap::getBool(int n) {
    Evaluator e(*this);
    const Node& f = e.usable(n);
    if (f.type != NodeType::boolean) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a boolean");
    requireRead(e, f, n);
    return e.getInt(n) != 0;
}

std::string NodeMap::getString(int n) {
    Evaluator e(*this);
    Node& f = e.usable(n);
    if (!isIntType(f.type) && !isFloatType(f.type) && f.type != NodeType::string && f.type != NodeType::stringReg)
        e.fail(f, GTW_ERR_WRONG_TYPE, "has no value that can be read as text");
    requireRead(e, f, n);
    if (f.type == NodeType::boolean) return e.getInt(n) ? "true" : "false";
    if (f.type == NodeType::enumeration) {
        const int64_t v = e.getInt(n);
        const EnumEntry* entry = entryFor(e, f, v);
        if (!entry) e.fail(f, GTW_ERR_INVALID_DATA, "no entry for value " + std::to_string(v) + "");
        return entry->name;
    }
    if (isIntType(f.type)) return std::to_string(e.getInt(n));
    if (isFloatType(f.type)) return formatNumber(e.getFloat(n));
    return e.getText(f);
}

void NodeMap::setInt(int n, int64_t value) {
    Evaluator e(*this);
    const Node& f = e.usable(n);
    if (!isIntType(f.type) || f.type == NodeType::boolean) e.fail(f, GTW_ERR_WRONG_TYPE, "is not an integer");
    requireWrite(e, f, n);
    if (f.type == NodeType::enumeration) {
        const EnumEntry* entry = entryFor(e, f, value);
        if (!entry) e.fail(f, GTW_ERR_INVALID_VALUE, "no entry for value " + std::to_string(value) + "");
        if (!e.entryAvailable(*entry)) e.fail(f, GTW_ERR_NOT_AVAILABLE, entry->name + " is currently not available");
    } else {
        const IntRange r = e.intRange(n);
        if (value < r.min || value > r.max)
            e.fail(f, GTW_ERR_INVALID_VALUE, std::to_string(value) + " is not between " + std::to_string(r.min) + " and " + std::to_string(r.max));
        if (r.inc > 1 && (static_cast<uint64_t>(value) - static_cast<uint64_t>(r.min)) % static_cast<uint64_t>(r.inc) != 0)
            e.fail(f, GTW_ERR_INVALID_VALUE, std::to_string(value) + " does not match the increment " + std::to_string(r.inc) + " starting at " + std::to_string(r.min));
        if (!f.validValues.empty() && std::find(f.validValues.begin(), f.validValues.end(), value) == f.validValues.end())
            e.fail(f, GTW_ERR_INVALID_VALUE, std::to_string(value) + " is not one of the allowed values");
    }
    e.setInt(n, value);
}

void NodeMap::setFloat(int n, double value) {
    Evaluator e(*this);
    const Node& f = e.usable(n);
    if (!isFloatType(f.type)) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a floating-point number");
    requireWrite(e, f, n);
    const FloatRange r = e.floatRange(n);
    if (!(value >= r.min && value <= r.max))
        e.fail(f, GTW_ERR_INVALID_VALUE, formatNumber(value) + " is not between " + formatNumber(r.min) + " and " + formatNumber(r.max));
    e.setFloat(n, value);
}

void NodeMap::setBool(int n, bool value) {
    Evaluator e(*this);
    const Node& f = e.usable(n);
    if (f.type != NodeType::boolean) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a boolean");
    requireWrite(e, f, n);
    e.setInt(n, value ? 1 : 0);
}

void NodeMap::setString(int n, const std::string& value) {
    Evaluator e(*this);
    Node& f = e.usable(n);
    if (f.type == NodeType::enumeration) {
        for (const EnumEntry& entry : f.entries)
            if (entry.name == value) return setInt(n, entry.value);
        e.fail(f, GTW_ERR_INVALID_VALUE, "entry does not exist: " + value);
    }
    if (f.type == NodeType::boolean) {
        if (value == "true" || value == "1") return setBool(n, true);
        if (value == "false" || value == "0") return setBool(n, false);
        e.fail(f, GTW_ERR_INVALID_VALUE, "expects true or false");
    }
    if (isIntType(f.type) || isFloatType(f.type)) {
        Number v;
        if (!parseNumber(value, v)) e.fail(f, GTW_ERR_INVALID_VALUE, "invalid number: " + value);
        if (isFloatType(f.type)) return setFloat(n, v.d);
        if (!v.whole) e.fail(f, GTW_ERR_INVALID_VALUE, "expects an integer: " + value);
        return setInt(n, v.i);
    }
    if (f.type != NodeType::string && f.type != NodeType::stringReg) e.fail(f, GTW_ERR_WRONG_TYPE, "has no value that can be written as text");
    requireWrite(e, f, n);
    e.setText(f, value);
}

size_t NodeMap::dataLength(int n) {
    Evaluator e(*this);
    Node& f = e.usable(n);
    if (!isRegisterType(f.type)) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a register");
    const Access a = e.access(n);
    if (a == Access::notImplemented || a == Access::notAvailable) e.fail(f, GTW_ERR_NOT_AVAILABLE, accessText(a));
    return e.registerLength(f);
}

void NodeMap::getData(int n, void* data, size_t size) {
    Evaluator e(*this);
    Node& f = e.usable(n);
    if (!isRegisterType(f.type)) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a register");
    requireRead(e, f, n);
    const auto& bytes = e.readRegister(f, e.registerLength(f));
    if (bytes.size() != size) e.fail(f, GTW_ERR_IO, "length of the register has changed");
    std::memcpy(data, bytes.data(), size);
}

void NodeMap::getStart(int n, void* data, size_t size) {
    Evaluator e(*this);
    Node& f = e.usable(n);
    if (!isRegisterType(f.type)) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a register");
    requireRead(e, f, n);
    if (size > e.registerLength(f)) e.fail(f, GTW_ERR_INVALID_VALUE, "register is shorter");
    e.readStart(f, data, size);
}

void NodeMap::setData(int n, const void* data, size_t size) {
    Evaluator e(*this);
    Node& f = e.usable(n);
    if (!isRegisterType(f.type)) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a register");
    requireWrite(e, f, n);
    const size_t length = e.registerLength(f);
    if (size > length) e.fail(f, GTW_ERR_INVALID_VALUE, "register has only " + std::to_string(length) + " bytes");
    const auto* bytes = static_cast<const unsigned char*>(data);
    e.writeRegister(f, std::vector<unsigned char>(bytes, bytes + size), length);
}

int64_t NodeMap::execute(int n) {
    Evaluator e(*this);
    Node& f = e.usable(n);
    if (f.type != NodeType::command) e.fail(f, GTW_ERR_WRONG_TYPE, "is not a command");
    requireWrite(e, f, n);
    const int64_t value = f.commandValue.kind == Source::Kind::node ? e.getInt(f.commandValue.node) : f.commandValue.constant.i;
    if (f.value.kind == Source::Kind::node) e.setInt(f.value.node, value);
    else f.value.constant.i = value;
    return value;
}

bool NodeMap::isDone(int n, int64_t value) {
    Evaluator e(*this, true);
    const Node& f = e.usable(n);
    if (f.value.kind != Source::Kind::node || !e.reachesRegister(f.value.node) || !e.readable(f.value.node)) return true;
    if (e.getInt(f.value.node) == value) return false;
    // Was während der Ausführung gelesen wurde, kann schon überholt sein.
    written();
    return true;
}

}
