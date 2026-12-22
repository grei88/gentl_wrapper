/**
 * @file nodeparser.cpp
 * @brief Einlesen der GenICam-XML mit pugixml.
 */
#include "nodeparser.h"

#include "error.h"

// pugixml vollständig in diese Datei holen und umbenennen: Programme, die selbst pugixml enthalten, linken sonst doppelte Symbole.
/** @cond */
#define pugi gtw_pugi
#define PUGIXML_HEADER_ONLY
#define PUGIXML_NO_XPATH
#include "pugixml.hpp"
/** @endcond */

#include <algorithm>
#include <cstring>

namespace gtwlib {

/// @brief Liest die XML Knoten für Knoten ein, siehe parseNodes().
class NodeParser {
public:
    /**
     * @brief Bereitet das Einlesen vor.
     * @param n Die Knoten
     * @param m Nummer jedes Knotens über seinen Namen
     */
    NodeParser(std::vector<Node>& n, std::unordered_map<std::string, int>& m) : nodes(n), names(m) {}

    /// @brief Liest die XML ein. @param xml Die XML @throws Failure wenn sie als Ganzes unbrauchbar ist
    void parse(const std::string& xml) {
        pugi::xml_document document;
        const auto result = document.load_buffer(xml.data(), xml.size());
        if (!result) throw Failure(GTW_ERR_INVALID_DATA, std::string("Camera XML: ") + result.description() + " at position " + std::to_string(result.offset));
        const pugi::xml_node root = document.child("RegisterDescription");
        if (!root) throw Failure(GTW_ERR_INVALID_DATA, "Camera XML: RegisterDescription is missing");
        group(root, 0);
    }

private:
    static std::string textOf(pugi::xml_node e) {
        std::string s;
        for (const pugi::xml_node c : e.children())
            if (c.type() == pugi::node_pcdata || c.type() == pugi::node_cdata) s += c.value();
        const char* const blank = " \t\r\n";
        const size_t a = s.find_first_not_of(blank);
        return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(blank) - a + 1);
    }

    int reference(const std::string& name) {
        const auto it = names.find(name);
        if (it != names.end()) return it->second;
        const int n = static_cast<int>(nodes.size());
        nodes.emplace_back();
        nodes.back().name = name;
        names.emplace(name, n);
        return n;
    }

    static NodeType typeOf(const std::string& tag) {
        static const std::unordered_map<std::string, NodeType> types = {
            {"Category", NodeType::category}, {"Integer", NodeType::integer}, {"IntReg", NodeType::intReg},
            {"MaskedIntReg", NodeType::maskedIntReg}, {"Float", NodeType::floatNode}, {"FloatReg", NodeType::floatReg},
            {"Boolean", NodeType::boolean}, {"Command", NodeType::command}, {"Enumeration", NodeType::enumeration},
            {"String", NodeType::string}, {"StringReg", NodeType::stringReg}, {"Register", NodeType::rawRegister},
            {"Port", NodeType::port}, {"IntSwissKnife", NodeType::intSwissKnife}, {"SwissKnife", NodeType::swissKnife},
            {"IntConverter", NodeType::intConverter}, {"Converter", NodeType::converter}};
        const auto it = types.find(tag);
        return it == types.end() ? NodeType::unsupported : it->second;
    }

    void group(pugi::xml_node parent, int depth) {
        if (depth > 50) throw Failure(GTW_ERR_INVALID_DATA, "Camera XML: groups are nested too deeply");
        for (const pugi::xml_node e : parent.children()) {
            if (e.type() != pugi::node_element) continue;
            const std::string tag = e.name();
            if (tag == "Group") {
                group(e, depth + 1);
            } else if (tag == "StructReg") {
                for (const pugi::xml_node entry : e.children("StructEntry")) define(entry, "MaskedIntReg", e);
            } else {
                define(e, tag, {});
            }
        }
    }

    void define(pugi::xml_node e, const std::string& tag, pugi::xml_node inherited) {
        const std::string name = e.attribute("Name").value();
        if (name.empty()) return;
        const int n = reference(name);
        if (nodes[static_cast<size_t>(n)].type != NodeType::missing) return;  // doppelter Name: der erste gilt
        fill(n, e, tag, inherited);
    }

    // Arbeitet auf einer Kopie, weil nodes beim Auflösen von Verweisen wachsen kann.
    void fill(int n, pugi::xml_node e, const std::string& tag, pugi::xml_node inherited) {
        Node node;
        node.name = nodes[static_cast<size_t>(n)].name;
        node.type = typeOf(tag);
        if (node.type == NodeType::unsupported) {
            node.problem = "Node type " + tag + " is not supported";
        } else {
            try {
                formulas = {};
                for (const pugi::xml_node c : e.children())
                    if (c.type() == pugi::node_element) element(node, c, c.name());
                for (const pugi::xml_node c : inherited.children()) {
                    const std::string childTag = c.name();
                    if (c.type() == pugi::node_element && childTag != "StructEntry" && !e.child(childTag.c_str())) element(node, c, childTag);
                }
                finish(node);
            } catch (const Failure& f) {
                node.problem = f.what();
            }
        }
        nodes[static_cast<size_t>(n)] = std::move(node);
    }

    static Number number(const std::string& text, const std::string& tag) {
        Number v;
        if (!parseNumber(text, v)) throw Failure(GTW_ERR_INVALID_DATA, "invalid number \"" + text + "\" in " + tag);
        return v;
    }
    Source source(pugi::xml_node e, const std::string& tag) {
        Source s;
        if (tag[0] == 'p') {
            s.kind = Source::Kind::node;
            s.node = reference(textOf(e));
        } else {
            s.constant = number(textOf(e), tag);
            s.kind = Source::Kind::constant;
        }
        return s;
    }
    int bit(pugi::xml_node e, const std::string& tag) {
        const Number v = number(textOf(e), tag);
        if (v.i < 0 || v.i > 63) throw Failure(GTW_ERR_INVALID_DATA, "invalid bit number");
        return static_cast<int>(v.i);
    }
    static void accessBits(const std::string& text, bool& read, bool& write) {
        read = text == "RO" || text == "RW";
        write = text == "WO" || text == "RW";
        if (!read && !write) throw Failure(GTW_ERR_INVALID_DATA, "unknown access mode \"" + text + "\"");
    }
    template <size_t N>
    static uint8_t indexOf(const std::string& text, const char* const (&values)[N]) {
        for (size_t i = 0; i < N; ++i)
            if (text == values[i]) return static_cast<uint8_t>(i);
        return 0;
    }

    void element(Node& node, pugi::xml_node e, const std::string& tag) {
        if (common(node, e, tag) || values(node, e, tag) || registers(node, e, tag) || maths(node, e, tag)) return;
        static const char* const ignored[] = {"Extension", "DocuURL", "IsDeprecated", "EventID", "pAlias", "pCastAlias", "pError", "Streamable",
                                              "pInvalidator", "DisplayNotation", "DisplayPrecision", "ImposedVisibility",
                                              "pBlockPolling", "Slope", "IsLinear", "CacheChunkData", "pTerminal", "pDependent"};
        for (const char* i : ignored)
            if (tag == i) return;
        throw Failure(GTW_ERR_UNSUPPORTED, "Element " + tag + " is not supported");
    }

    bool common(Node& node, pugi::xml_node e, const std::string& tag) {
        static const char* const visibilities[] = {"Beginner", "Expert", "Guru", "Invisible"};
        static const char* const representations[] = {"PureNumber", "Linear", "Logarithmic", "Boolean", "HexNumber", "IPV4Address", "MACAddress"};
        if (tag == "DisplayName") node.displayName = textOf(e);
        else if (tag == "ToolTip") node.toolTip = textOf(e);
        else if (tag == "Description") node.description = textOf(e);
        else if (tag == "Unit") node.unit = textOf(e);
        else if (tag == "Visibility") node.visibility = indexOf(textOf(e), visibilities);
        else if (tag == "Representation") node.representation = indexOf(textOf(e), representations);
        else if (tag == "pIsImplemented") node.isImplemented = reference(textOf(e));
        else if (tag == "pIsAvailable") node.isAvailable = reference(textOf(e));
        else if (tag == "pIsLocked") node.isLocked = reference(textOf(e));
        else if (tag == "ImposedAccessMode") accessBits(textOf(e), node.imposedRead, node.imposedWrite);
        else if (tag == "pFeature") node.features.push_back(reference(textOf(e)));
        else if (tag == "pSelected") node.selected.push_back(reference(textOf(e)));
        else if (tag == "Cachable") node.cachable = textOf(e) != "NoCache";
        else if (tag == "PollingTime") node.pollingTime = number(textOf(e), tag).i;
        else if ((tag == "ChunkID" || tag == "EventID") && node.type == NodeType::port) {
            // Hexadezimal ohne 0x
            std::string text = textOf(e);
            if (text.compare(0, 2, "0x") != 0 && text.compare(0, 2, "0X") != 0) text.insert(0, "0x");
            node.portId.constant = number(text, tag);
            node.portId.kind = Source::Kind::constant;
            node.portKind = tag == "ChunkID" ? Node::PortKind::chunk : Node::PortKind::event;
        } else if (tag == "pChunkID") {
            node.portId = source(e, tag);
            node.portKind = Node::PortKind::chunk;
        }
        else if (tag == "SwapEndianess") {
            if (textOf(e) == "Yes") throw Failure(GTW_ERR_UNSUPPORTED, "SwapEndianess is not supported");
        } else return false;
        return true;
    }

    bool values(Node& node, pugi::xml_node e, const std::string& tag) {
        if (tag == "Value" && node.type == NodeType::string) {
            node.text = textOf(e);
            node.value.kind = Source::Kind::constant;
        } else if (tag == "Value" || tag == "pValue") {
            node.value = source(e, tag);
        } else if (tag == "ValueDefault" || tag == "pValueDefault") {
            node.value = source(e, tag);
        } else if (tag == "pValueCopy") {
            (node.value ? node.copiesAfter : node.copiesBefore).push_back(reference(textOf(e)));
        } else if (tag == "ValueIndexed" || tag == "pValueIndexed") {
            node.indexed[number(e.attribute("Index").value(), "Index").i] = source(e, tag);
        } else if (tag == "pIndex" && !isRegister(node.type)) {
            node.index = reference(textOf(e));
        } else if (tag == "Min" || tag == "pMin") {
            node.minimum = source(e, tag);
        } else if (tag == "Max" || tag == "pMax") {
            node.maximum = source(e, tag);
        } else if (tag == "Inc" || tag == "pInc") {
            node.increment = source(e, tag);
        } else if (tag == "ValidValueSet" || tag == "ValidValuesSet") {
            const std::string list = textOf(e);
            for (size_t a = 0; a < list.size();) {
                const size_t b = std::min(list.find(';', a), list.size());
                if (list.find_first_not_of(" \t\r\n", a) < b) node.validValues.push_back(number(list.substr(a, b - a), tag).i);
                a = b + 1;
            }
        } else if (tag == "OnValue") {
            node.onValue = number(textOf(e), tag).i;
        } else if (tag == "OffValue") {
            node.offValue = number(textOf(e), tag).i;
        } else if (tag == "CommandValue" || tag == "pCommandValue") {
            node.commandValue = source(e, tag);
        } else if (tag == "EnumEntry") {
            enumEntry(node, e);
        } else {
            return false;
        }
        return true;
    }

    void enumEntry(Node& node, pugi::xml_node e) {
        EnumEntry entry;
        const std::string symbolic = textOf(e.child("Symbolic"));
        entry.name = symbolic.empty() ? e.attribute("Name").value() : symbolic;
        entry.displayName = textOf(e.child("DisplayName"));
        entry.value = number(textOf(e.child("Value")), "EnumEntry").i;
        const pugi::xml_node numeric = e.child("NumericValue");
        entry.numeric = numeric ? number(textOf(numeric), "NumericValue").d : static_cast<double>(entry.value);
        if (const pugi::xml_node c = e.child("pIsImplemented")) entry.isImplemented = reference(textOf(c));
        if (const pugi::xml_node c = e.child("pIsAvailable")) entry.isAvailable = reference(textOf(c));
        node.entries.push_back(std::move(entry));
    }

    static bool isRegister(NodeType t) {
        return t == NodeType::intReg || t == NodeType::maskedIntReg || t == NodeType::floatReg || t == NodeType::stringReg || t == NodeType::rawRegister;
    }

    bool registers(Node& node, pugi::xml_node e, const std::string& tag) {
        if (!isRegister(node.type)) return false;
        if (tag == "Address" || tag == "pAddress") {
            Node::AddressPart part;
            part.base = source(e, tag);
            node.address.push_back(part);
        } else if (tag == "pIndex") {
            Node::AddressPart part;
            part.base = source(e, tag);
            part.isIndex = true;
            if (const auto offset = e.attribute("Offset")) {
                part.offset.constant = number(offset.value(), "Offset");
                part.offset.kind = Source::Kind::constant;
            } else if (const auto pOffset = e.attribute("pOffset")) {
                part.offset.node = reference(pOffset.value());
                part.offset.kind = Source::Kind::node;
            }
            node.address.push_back(part);
        } else if (tag == "IntSwissKnife") {
            // Eingebettete Formel als eigener Knoten. Der Name mit Schrägstrich kann in der XML nicht vorkommen.
            const std::string name = node.name + "/address" + std::to_string(node.address.size());
            const int n = reference(name);
            const Formulas outer = std::move(formulas);
            fill(n, e, tag, {});
            formulas = outer;
            Node::AddressPart part;
            part.base.kind = Source::Kind::node;
            part.base.node = n;
            node.address.push_back(part);
        } else if (tag == "Length" || tag == "pLength") {
            node.length = source(e, tag);
        } else if (tag == "AccessMode") {
            accessBits(textOf(e), node.readable, node.writable);
        } else if (tag == "pPort") {
            node.port = reference(textOf(e));
        } else if (tag == "Endianess") {
            node.bigEndian = textOf(e) == "BigEndian";
        } else if (tag == "Sign") {
            node.isSigned = textOf(e) == "Signed";
        } else if (tag == "LSB") {
            node.lsb = bit(e, tag);
        } else if (tag == "MSB") {
            node.msb = bit(e, tag);
        } else if (tag == "Bit") {
            node.lsb = node.msb = bit(e, tag);
        } else {
            return false;
        }
        return true;
    }

    struct Formulas {
        std::string from, to;
        std::unordered_map<std::string, std::string> expressions;
    };

    bool maths(Node& node, pugi::xml_node e, const std::string& tag) {
        if (tag == "pVariable") {
            Node::Variable v;
            v.name = e.attribute("Name").value();
            v.node = reference(textOf(e));
            const size_t dot = v.name.find('.');
            const std::string member = dot == std::string::npos ? std::string() : v.name.substr(dot + 1);
            using Member = Node::Variable::Member;
            if (member.empty() || member == "Value") v.member = Member::value;
            else if (member == "Min") v.member = Member::minimum;
            else if (member == "Max") v.member = Member::maximum;
            else if (member == "Inc") v.member = Member::increment;
            else if (member.compare(0, 6, "Entry.") == 0) v.member = Member::entry, v.entry = member.substr(6);
            else throw Failure(GTW_ERR_UNSUPPORTED, "Variable " + v.name + " is not supported");
            node.variables.push_back(std::move(v));
        } else if (tag == "Constant" || tag == "Expression") {
            formulas.expressions[e.attribute("Name").value()] = textOf(e);
        } else if (tag == "Formula" || tag == "FormulaFrom") {
            formulas.from = textOf(e);
        } else if (tag == "FormulaTo") {
            formulas.to = textOf(e);
        } else {
            return false;
        }
        return true;
    }

    // Prüft, was für den Typ unbedingt nötig ist, und übersetzt die Formeln.
    void finish(Node& node) {
        const auto need = [](bool ok, const char* what) {
            if (!ok) throw Failure(GTW_ERR_INVALID_DATA, std::string(what) + " is missing");
        };
        const NodeType t = node.type;
        if (isRegister(t)) {
            need(!node.address.empty(), "address");
            need(bool(node.length), "length");
            need(node.port >= 0, "Port");
            if (t == NodeType::maskedIntReg) need(node.lsb >= 0 && node.msb >= 0, "bit range");
        }
        if (t == NodeType::integer || t == NodeType::floatNode || t == NodeType::boolean || t == NodeType::command || t == NodeType::enumeration ||
            t == NodeType::string)
            need(node.value || (node.index >= 0 && !node.indexed.empty()), "value");
        if (t == NodeType::command) need(bool(node.commandValue), "CommandValue");
        const bool converter = t == NodeType::converter || t == NodeType::intConverter;
        if (converter) need(node.value.kind == Source::Kind::node, "pValue");
        if (converter || t == NodeType::swissKnife || t == NodeType::intSwissKnife) {
            // Beim Converter heißt der Wert der Gegenseite TO bzw. FROM und bekommt die Nummer hinter den Variablen.
            const int other = static_cast<int>(node.variables.size());
            const char* otherName = converter ? "TO" : nullptr;
            Formula::Symbols symbols;
            symbols.variable = [&](const std::string& id) {
                for (size_t i = 0; i < node.variables.size(); ++i)
                    if (node.variables[i].name == id) return static_cast<int>(i);
                return otherName && id == otherName ? other : -1;
            };
            symbols.expression = [&](const std::string& id) -> const std::string* {
                const auto it = formulas.expressions.find(id);
                return it == formulas.expressions.end() ? nullptr : &it->second;
            };
            node.formula = Formula::parse(formulas.from, symbols);
            if (converter) {
                otherName = "FROM";
                node.formulaTo = Formula::parse(formulas.to, symbols);
            }
        }
    }

    std::vector<Node>& nodes;
    std::unordered_map<std::string, int>& names;
    Formulas formulas;
};

void parseNodes(const std::string& xml, std::vector<Node>& nodes, std::unordered_map<std::string, int>& names) { NodeParser(nodes, names).parse(xml); }

}
