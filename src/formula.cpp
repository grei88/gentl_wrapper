/**
 * @file formula.cpp
 * @brief Zahlen lesen und ausgeben, Formeln übersetzen und rechnen.
 */
#include "formula.h"

#include "error.h"

#include <charconv>
#include <cmath>
#include <limits>
#include <type_traits>

namespace gtwlib {
namespace {

constexpr int maxDepth = 500;       // Auswertung
constexpr int maxParserLevel = 1000;  // je Klammer und je ":"-Zweig zwei Stufen
constexpr int maxSteps = 500000;
constexpr size_t maxNodes = 20000;

[[noreturn]] void bad(const std::string& text) { throw Failure(GTW_ERR_INVALID_DATA, "Formula: " + text); }

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isHex(char c) { return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

// Rechnen mit Überlauf wie auf der Hardware, aber ohne undefiniertes Verhalten.
int64_t wrap(uint64_t v) { return static_cast<int64_t>(v); }
uint64_t bits(int64_t v) { return static_cast<uint64_t>(v); }

int64_t add(int64_t a, int64_t b, bool& overflow) {
    const int64_t r = wrap(bits(a) + bits(b));
    if ((a >= 0) == (b >= 0) && (r >= 0) != (a >= 0)) overflow = true;
    return r;
}
int64_t subtract(int64_t a, int64_t b, bool& overflow) {
    const int64_t r = wrap(bits(a) - bits(b));
    if ((a >= 0) != (b >= 0) && (r >= 0) != (a >= 0)) overflow = true;
    return r;
}
int64_t multiply(int64_t a, int64_t b, bool& overflow) {
    constexpr int64_t lowest = std::numeric_limits<int64_t>::min();
    const int64_t r = wrap(bits(a) * bits(b));
    if (a != 0 && ((a == -1 && b == lowest) || (b == -1 && a == lowest) || (a != -1 && r / a != b))) overflow = true;
    return r;
}
int64_t divide(int64_t a, int64_t b) {
    if (b == 0) bad("division by 0");
    return b == -1 ? wrap(0 - bits(a)) : a / b;
}
int64_t power(int64_t base, int64_t exponent, bool& overflow) {
    if (exponent < 0) return base == 1 ? 1 : base == -1 ? (exponent % 2 ? -1 : 1) : 0;
    int64_t r = 1;
    while (exponent) {
        if (exponent & 1) r = multiply(r, base, overflow);
        exponent >>= 1;
        if (exponent) base = multiply(base, base, overflow);
    }
    return r;
}
int64_t shiftLeft(int64_t a, int64_t n) { return n < 0 || n > 63 ? 0 : wrap(bits(a) << n); }
int64_t shiftRight(int64_t a, int64_t n) { return n < 0 || n > 63 ? (a < 0 ? -1 : 0) : a >> n; }

}

bool parseNumber(const std::string& text, Number& out) {
    size_t begin = 0, end = text.size();
    while (begin < end && isSpace(text[begin])) ++begin;
    while (end > begin && isSpace(text[end - 1])) --end;
    const char* p = text.data() + begin;
    const char* const e = text.data() + end;
    bool negative = false;
    if (p != e && (*p == '+' || *p == '-')) negative = *p++ == '-';
    if (p == e || *p == '+' || *p == '-') return false;

    if (e - p > 2 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        uint64_t v = 0;
        const auto r = std::from_chars(p + 2, e, v, 16);
        if (r.ec != std::errc() || r.ptr != e) return false;
        out.i = wrap(negative ? 0 - v : v);
        out.d = static_cast<double>(out.i);
        out.whole = true;
        return true;
    }
    uint64_t v = 0;
    const auto r = std::from_chars(p, e, v, 10);
    constexpr uint64_t half = uint64_t{1} << 63;
    if (r.ec == std::errc() && r.ptr == e && (v < half || (negative && v == half))) {
        out.i = wrap(negative ? 0 - v : v);
        out.d = static_cast<double>(out.i);
        out.whole = true;
        return true;
    }
    double d = 0;
    const auto f = std::from_chars(p, e, d);
    if (f.ec != std::errc() || f.ptr != e) return false;
    out.d = negative ? -d : d;
    out.i = roundToInt(out.d);
    out.whole = std::floor(d) == d && d < 9.2e18;
    return true;
}

int64_t roundToInt(double d) {
    if (std::isnan(d)) return 0;
    if (d >= 9223372036854775807.0) return std::numeric_limits<int64_t>::max();
    if (d <= -9223372036854775808.0) return std::numeric_limits<int64_t>::min();
    return static_cast<int64_t>(std::round(d));
}

std::string formatNumber(double d) {
    char text[64];
    // Übliche Größenordnungen ohne Exponent: 900000 statt 9e+05
    const double size = std::fabs(d);
    const bool plain = d == 0 || (size >= 1e-5 && size < 1e15);
    const auto r = plain ? std::to_chars(text, text + sizeof text, d, std::chars_format::fixed) : std::to_chars(text, text + sizeof text, d);
    return std::string(text, r.ptr);
}

void Budget::enter() {
    if (depth >= maxDepth) throw Failure(GTW_ERR_INVALID_DATA, "Camera XML: references are circular or nested too deeply");
    if (++steps > maxSteps) throw Failure(GTW_ERR_INVALID_DATA, "Camera XML: evaluation is too expensive");
    ++depth;
}

/// @brief Übersetzt den Text einer Formel in den Baum von Formula, mit Rangfolge der Operatoren wie in C.
class FormulaParser {
    using Op = Formula::Op;

public:
    /**
     * @brief Bereitet das Übersetzen vor.
     * @param f   Ziel, die Knoten werden angehängt
     * @param s   Erlaubte Namen
     * @param t   Der Text
     * @param sub true bei einer Teilformel, die selbst keine Teilformeln verwenden darf
     */
    FormulaParser(Formula& f, const Formula::Symbols& s, const std::string& t, bool sub) : formula(f), symbols(s), text(t), isSub(sub) {}

    /// @brief Übersetzt den ganzen Text. @return Nummer der Wurzel @throws Failure bei Syntaxfehlern
    int parseAll() {
        const int n = conditional();
        skip();
        if (pos != text.size()) bad("unexpected character at position " + std::to_string(pos + 1) + " in \"" + text + "\"");
        return n;
    }

private:
    struct Level {
        FormulaParser& p;
        explicit Level(FormulaParser& parser) : p(parser) {
            if (++p.level > maxParserLevel) bad("nested too deeply");
        }
        ~Level() { --p.level; }
    };

    void skip() {
        while (pos < text.size() && isSpace(text[pos])) ++pos;
    }
    bool take(const char* token) {
        skip();
        const size_t n = std::char_traits<char>::length(token);
        if (text.compare(pos, n, token) != 0) return false;
        pos += n;
        return true;
    }
    void expect(const char* token) {
        if (!take(token)) bad(std::string("\"") + token + "\" is missing at position " + std::to_string(pos + 1) + " in \"" + text + "\"");
    }
    int make(Op op, int a = -1, int b = -1, int c = -1) {
        if (formula.nodes.size() >= maxNodes) bad("too long");
        Formula::Node n;
        n.op = op;
        n.a = a;
        n.b = b;
        n.c = c;
        formula.nodes.push_back(n);
        return static_cast<int>(formula.nodes.size()) - 1;
    }

    int conditional() {
        const Level guard(*this);
        const int condition = binary(0);
        if (!take("?")) return condition;
        const int yes = conditional();
        expect(":");
        const int no = conditional();
        return make(Op::conditional, condition, yes, no);
    }

    // Operator an der aktuellen Stelle mit seiner Rangfolge wie in C. Höher bindet stärker.
    bool peekOperator(Op& op, int& rank, size_t& length) {
        skip();
        static const struct {
            const char* token;
            Op op;
            int rank;
        } table[] = {{"||", Op::logicalOr, 1}, {"&&", Op::logicalAnd, 2}, {"<>", Op::notEqual, 6}, {"!=", Op::notEqual, 6},
                     {"==", Op::equal, 6}, {"<=", Op::lessEqual, 7}, {">=", Op::greaterEqual, 7}, {"<<", Op::shiftLeft, 8},
                     {">>", Op::shiftRight, 8}, {"**", Op::power, 11}, {"|", Op::bitOr, 3}, {"^", Op::bitXor, 4}, {"&", Op::bitAnd, 5},
                     {"=", Op::equal, 6}, {"<", Op::less, 7}, {">", Op::greater, 7}, {"+", Op::add, 9}, {"-", Op::subtract, 9},
                     {"*", Op::multiply, 10}, {"/", Op::divide, 10}, {"%", Op::remainder, 10}};
        for (const auto& t : table) {
            const size_t n = std::char_traits<char>::length(t.token);
            if (text.compare(pos, n, t.token) == 0) {
                op = t.op;
                rank = t.rank;
                length = n;
                return true;
            }
        }
        return false;
    }

    int binary(int minimum) {
        int left = unary();
        Op op{};
        int rank = 0;
        size_t length = 0;
        while (peekOperator(op, rank, length) && rank > minimum && op != Op::power) {
            pos += length;
            const int right = binary(rank);
            left = make(op, left, right);
        }
        return left;
    }

    int unary() {
        const Level guard(*this);  // begrenzt auch Ketten wie "- - - 1"
        if (take("-")) return make(Op::negate, unary());
        if (take("+")) return unary();
        if (take("~")) return make(Op::bitNot, unary());
        skip();
        if (text.compare(pos, 2, "!=") != 0 && take("!")) return make(Op::logicalNot, unary());
        const int base = primary();
        return take("**") ? make(Op::power, base, unary()) : base;
    }

    int primary() {
        if (take("(")) {
            const int n = conditional();
            expect(")");
            return n;
        }
        if (pos < text.size() && (isDigit(text[pos]) || text[pos] == '.')) return number();
        if (pos < text.size() && isAlpha(text[pos])) return name();
        bad("value is missing at position " + std::to_string(pos + 1) + " in \"" + text + "\"");
    }

    int number() {
        const size_t start = pos;
        if (text[pos] == '0' && pos + 1 < text.size() && (text[pos + 1] == 'x' || text[pos + 1] == 'X')) {
            pos += 2;
            while (pos < text.size() && isHex(text[pos])) ++pos;
        } else {
            while (pos < text.size() && (isDigit(text[pos]) || text[pos] == '.')) ++pos;
            if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E')) {
                size_t p = pos + 1;
                if (p < text.size() && (text[p] == '+' || text[p] == '-')) ++p;
                if (p < text.size() && isDigit(text[p])) {
                    while (p < text.size() && isDigit(text[p])) ++p;
                    pos = p;
                }
            }
        }
        const int n = make(Op::number);
        const std::string token = text.substr(start, pos - start);
        if (!parseNumber(token, formula.nodes[static_cast<size_t>(n)].number)) bad("invalid number \"" + token + "\"");
        return n;
    }

    int name() {
        const size_t start = pos;
        while (pos < text.size() && (isAlpha(text[pos]) || isDigit(text[pos]) || text[pos] == '.' || text[pos] == ':')) {
            // Der Doppelpunkt gehört nur in "a::b" zum Namen, sonst zu "? :".
            if (text[pos] == ':') {
                if (text.compare(pos, 2, "::") != 0) break;
                ++pos;
            }
            ++pos;
        }
        const std::string id = text.substr(start, pos - start);

        // Namen aus der XML gehen vor, damit eine Variable zum Beispiel E heißen darf.
        const int variable = symbols.variable(id);
        if (variable >= 0) return make(Op::variable, variable);
        if (const std::string* expression = symbols.expression(id)) {
            if (isSub) bad("subexpression \"" + id + "\" inside a subexpression");
            return FormulaParser(formula, symbols, *expression, true).parseAll();
        }
        if (id == "PI" || id == "E") {
            const int n = make(Op::number);
            Number& v = formula.nodes[static_cast<size_t>(n)].number;
            v.d = id == "PI" ? 3.14159265358979323846 : 2.71828182845904523536;
            v.i = roundToInt(v.d);
            v.whole = false;
            return n;
        }
        static const struct {
            const char* name;
            Op op;
        } functions[] = {{"SGN", Op::sgn}, {"NEG", Op::negate}, {"ABS", Op::abs}, {"SIN", Op::sin}, {"COS", Op::cos}, {"TAN", Op::tan},
                         {"ASIN", Op::asin}, {"ACOS", Op::acos}, {"ATAN", Op::atan}, {"EXP", Op::exp}, {"LN", Op::ln}, {"LG", Op::lg},
                         {"SQRT", Op::sqrt}, {"TRUNC", Op::trunc}, {"FLOOR", Op::floor}, {"CEIL", Op::ceil}, {"ROUND", Op::round}};
        for (const auto& f : functions) {
            if (id != f.name) continue;
            expect("(");
            const int a = conditional();
            const int b = f.op == Op::round && take(",") ? conditional() : -1;
            expect(")");
            return make(f.op, a, b);
        }
        bad("unknown name \"" + id + "\" in \"" + text + "\"");
    }

    Formula& formula;
    const Formula::Symbols& symbols;
    const std::string& text;
    const bool isSub;
    size_t pos = 0;
    int level = 0;
};

Formula Formula::parse(const std::string& text, const Symbols& symbols) {
    Formula f;
    f.root = FormulaParser(f, symbols, text, false).parseAll();
    return f;
}

template <class T, class V>
T Formula::eval(int index, const V& variable, Budget& budget, bool& overflow) const {
    constexpr bool isInt = std::is_same<T, int64_t>::value;
    const BudgetScope scope(budget);
    const auto sub = [&](int i) { return eval<T>(i, variable, budget, overflow); };
    // Lange Ketten aus "? :" ohne Rekursion abarbeiten.
    while (nodes[static_cast<size_t>(index)].op == Op::conditional) {
        const Node& n = nodes[static_cast<size_t>(index)];
        index = sub(n.a) != T(0) ? n.b : n.c;
    }
    const Node& n = nodes[static_cast<size_t>(index)];
    switch (n.op) {
    case Op::number:
        if constexpr (isInt) return n.number.i;
        else return n.number.d;
    case Op::variable: return variable(n.a);
    case Op::logicalOr: return T(sub(n.a) != T(0) || sub(n.b) != T(0));
    case Op::logicalAnd: return T(sub(n.a) != T(0) && sub(n.b) != T(0));
    default: break;
    }

    const T a = sub(n.a);
    const T b = n.b >= 0 ? sub(n.b) : T(0);
    // Bitoperationen gibt es auch in Gleitkommaformeln, dort auf der ganzen Zahl.
    const auto whole = [](T v) {
        if constexpr (isInt) return v;
        else return roundToInt(v);
    };
    switch (n.op) {
    case Op::bitOr: return static_cast<T>(whole(a) | whole(b));
    case Op::bitXor: return static_cast<T>(whole(a) ^ whole(b));
    case Op::bitAnd: return static_cast<T>(whole(a) & whole(b));
    case Op::bitNot: return static_cast<T>(~whole(a));
    case Op::shiftLeft: return static_cast<T>(shiftLeft(whole(a), whole(b)));
    case Op::shiftRight: return static_cast<T>(shiftRight(whole(a), whole(b)));
    case Op::equal: return T(a == b);
    case Op::notEqual: return T(a != b);
    case Op::less: return T(a < b);
    case Op::greater: return T(a > b);
    case Op::lessEqual: return T(a <= b);
    case Op::greaterEqual: return T(a >= b);
    case Op::logicalNot: return T(a == T(0));
    case Op::sgn: return T(a > T(0)) - T(a < T(0));
    default: break;
    }
    if constexpr (isInt) {
        switch (n.op) {
        case Op::add: return add(a, b, overflow);
        case Op::subtract: return subtract(a, b, overflow);
        case Op::multiply: return multiply(a, b, overflow);
        case Op::divide: return divide(a, b);
        case Op::remainder: return subtract(a, multiply(divide(a, b), b, overflow), overflow);
        case Op::power: return power(a, b, overflow);
        case Op::negate: return subtract(0, a, overflow);
        case Op::abs: return a < 0 ? subtract(0, a, overflow) : a;
        case Op::trunc:
        case Op::floor:
        case Op::ceil:
        case Op::round: return a;
        default: throw Failure(GTW_ERR_INVALID_DATA, "Formula: function is only allowed for floating-point numbers");
        }
    } else {
        switch (n.op) {
        case Op::add: return a + b;
        case Op::subtract: return a - b;
        case Op::multiply: return a * b;
        case Op::divide: return a / b;
        case Op::remainder: return std::fmod(a, b);
        case Op::power: return std::pow(a, b);
        case Op::negate: return -a;
        case Op::abs: return std::fabs(a);
        case Op::sin: return std::sin(a);
        case Op::cos: return std::cos(a);
        case Op::tan: return std::tan(a);
        case Op::asin: return std::asin(a);
        case Op::acos: return std::acos(a);
        case Op::atan: return std::atan(a);
        case Op::exp: return std::exp(a);
        case Op::ln: return std::log(a);
        case Op::lg: return std::log10(a);
        case Op::sqrt: return std::sqrt(a);
        case Op::trunc: return std::trunc(a);
        case Op::floor: return std::floor(a);
        case Op::ceil: return std::ceil(a);
        case Op::round: {
            const double scale = std::pow(10.0, std::round(b));
            return std::round(a * scale) / scale;
        }
        default: throw Failure(GTW_ERR_INTERNAL, "Formula: unknown operation");
        }
    }
}

int64_t Formula::evalInt(const std::function<int64_t(int)>& variable, Budget& budget, bool* overflow) const {
    bool flag = false;
    const int64_t v = eval<int64_t>(root, variable, budget, flag);
    if (overflow) *overflow = flag;
    return v;
}

double Formula::evalFloat(const std::function<double(int)>& variable, Budget& budget) const {
    bool flag = false;
    return eval<double>(root, variable, budget, flag);
}

}
