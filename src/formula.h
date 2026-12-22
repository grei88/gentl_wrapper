/**
 * @file formula.h
 * @brief Formeln aus SwissKnife und Converter. Syntax nach dem GenICam-Standard 2.1.1, Abschnitt 2.8.13.
 */
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace gtwlib {

/// @brief Zahl aus der XML oder vom Benutzer, als ganze Zahl und als Gleitkommazahl.
struct Number {
    int64_t i = 0;      ///< Als ganze Zahl, gerundet
    double d = 0;       ///< Als Gleitkommazahl
    bool whole = true;  ///< Ohne Nachkommateil und im Bereich von int64
};

/**
 * @brief Liest eine Zahl: dezimal, 0x hexadezimal oder Gleitkomma, unabhängig von der Ländereinstellung.
 * @param text Der Text, Leerraum am Rand ist erlaubt
 * @param out  Die Zahl
 * @return false bei ungültigem Text
 */
bool parseNumber(const std::string& text, Number& out);
/**
 * @brief Rundet kaufmännisch, begrenzt auf int64. NaN wird 0.
 * @param d Die Zahl
 * @return Die gerundete Zahl
 */
int64_t roundToInt(double d);
/**
 * @brief Kürzeste Darstellung, die beim Lesen denselben Wert ergibt. Übliche Größen ohne Exponent.
 * @param d Die Zahl
 * @return Der Text, immer mit Dezimalpunkt statt Komma
 */
std::string formatNumber(double d);

/**
 * @brief Zählt Rechenschritte und Tiefe über verschachtelte Formeln und Knoten hinweg.
 *
 * Die XML kommt aus dem Gerät, deshalb dürfen Zyklen und aufgeblähte Formeln das Programm nicht lahmlegen.
 */
struct Budget {
    int depth = 0;  ///< Aktuelle Tiefe
    int steps = 0;  ///< Bisherige Schritte
    /// @brief Eine Stufe tiefer. @throws Failure wenn eine Grenze erreicht ist
    void enter();
    /// @brief Eine Stufe zurück.
    void leave() { --depth; }
};
/// @brief Ruft Budget::enter() und am Ende Budget::leave() auf.
struct BudgetScope {
    /// @brief Betritt die Stufe. @param b Das Budget
    explicit BudgetScope(Budget& b) : budget(b) { budget.enter(); }
    /// @brief Verlässt die Stufe.
    ~BudgetScope() { budget.leave(); }
    BudgetScope(const BudgetScope&) = delete;
    BudgetScope& operator=(const BudgetScope&) = delete;
    Budget& budget;  ///< Das Budget
};

/// @brief Eine übersetzte Formel als Baum.
class Formula {
public:
    /// @brief Namen, die eine Formel verwenden darf.
    struct Symbols {
        std::function<int(const std::string&)> variable;                  ///< Nummer einer Variablen oder -1
        std::function<const std::string*(const std::string&)> expression; ///< Text einer Konstanten oder Teilformel oder nullptr
    };

    /**
     * @brief Übersetzt eine Formel.
     * @param text    Die Formel
     * @param symbols Erlaubte Namen
     * @return Die Formel
     * @throws Failure bei Syntaxfehlern und unbekannten Namen
     */
    static Formula parse(const std::string& text, const Symbols& symbols);

    /**
     * @brief Rechnet mit ganzen Zahlen. Variablen werden erst gelesen, wenn die Formel sie braucht.
     * @param variable Wert einer Variablen über ihre Nummer
     * @param budget   Grenze für Tiefe und Schritte
     * @param overflow Wird true bei Überlauf, darf nullptr sein
     * @return Das Ergebnis
     * @throws Failure bei Division durch 0 oder Gleitkomma-Funktionen
     */
    int64_t evalInt(const std::function<int64_t(int)>& variable, Budget& budget, bool* overflow = nullptr) const;
    /**
     * @brief Rechnet mit Gleitkommazahlen.
     * @param variable Wert einer Variablen über ihre Nummer
     * @param budget   Grenze für Tiefe und Schritte
     * @return Das Ergebnis
     */
    double evalFloat(const std::function<double(int)>& variable, Budget& budget) const;

    /// @brief Ob keine Formel übersetzt wurde. @return true ohne Formel
    bool empty() const { return root < 0; }

private:
    friend class FormulaParser;
    /// @brief Rechenschritt eines Knotens.
    enum class Op : uint8_t {
        number, variable, conditional, logicalOr, logicalAnd, bitOr, bitXor, bitAnd, equal, notEqual, less, greater, lessEqual,
        greaterEqual, shiftLeft, shiftRight, add, subtract, multiply, divide, remainder, power, negate, bitNot, logicalNot,
        sgn, abs, sin, cos, tan, asin, acos, atan, exp, ln, lg, sqrt, trunc, floor, ceil, round
    };
    /// @brief Ein Knoten des Baums.
    struct Node {
        Op op;          ///< Rechenschritt
        int a = -1;     ///< Erster Operand, bei variable die Nummer der Variablen
        int b = -1;     ///< Zweiter Operand
        int c = -1;     ///< Dritter Operand, nur bei conditional
        Number number;  ///< Bei number der Wert
    };
    /**
     * @brief Rechnet einen Teilbaum.
     * @param index    Nummer des Knotens
     * @param variable Wert einer Variablen
     * @param budget   Grenze für Tiefe und Schritte
     * @param overflow Wird true bei Überlauf
     * @return Das Ergebnis
     */
    template <class T, class V>
    T eval(int index, const V& variable, Budget& budget, bool& overflow) const;

    std::vector<Node> nodes;  ///< Alle Knoten
    int root = -1;            ///< Wurzel, -1 ohne Formel
};

}
