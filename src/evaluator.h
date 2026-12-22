/**
 * @file evaluator.h
 * @brief Auswertung eines einzelnen Aufrufs der NodeMap. Nur für nodemap.cpp und evaluator.cpp gedacht.
 */
#pragma once

#include "nodemap.h"

#include "error.h"

#include <map>
#include <tuple>
#include <utility>

namespace gtwlib {

/**
 * @brief Ob ein Knotentyp eine ganze Zahl liefert.
 * @param t Der Typ
 * @return true bei Integer, IntReg, MaskedIntReg, Boolean, Enumeration, IntSwissKnife und IntConverter
 */
inline bool isIntType(NodeType t) {
    return t == NodeType::integer || t == NodeType::intReg || t == NodeType::maskedIntReg || t == NodeType::boolean || t == NodeType::enumeration ||
           t == NodeType::intSwissKnife || t == NodeType::intConverter;
}
/**
 * @brief Ob ein Knotentyp eine Gleitkommazahl liefert.
 * @param t Der Typ
 * @return true bei Float, FloatReg, SwissKnife und Converter
 */
inline bool isFloatType(NodeType t) {
    return t == NodeType::floatNode || t == NodeType::floatReg || t == NodeType::swissKnife || t == NodeType::converter;
}
/**
 * @brief Ob ein Knotentyp direkt auf Register zugreift.
 * @param t Der Typ
 * @return true bei IntReg, MaskedIntReg, FloatReg, StringReg und Register
 */
inline bool isRegisterType(NodeType t) {
    return t == NodeType::intReg || t == NodeType::maskedIntReg || t == NodeType::floatReg || t == NodeType::stringReg || t == NodeType::rawRegister;
}

/**
 * @brief Wertet Knoten für einen Aufruf der NodeMap aus.
 *
 * Liest jedes Register höchstens einmal, solange nichts geschrieben wird, oder nimmt es aus dem RegisterCache.
 * Prüft selbst keine Zugriffsrechte und Grenzen, das macht NodeMap für das angesprochene Feature.
 * Rekursion und Rechenschritte sind über ein Budget begrenzt.
 */
class Evaluator {
public:
    /**
     * @brief Neue Auswertung.
     * @param m     Die NodeMap
     * @param fresh true: am RegisterCache vorbei lesen
     */
    explicit Evaluator(NodeMap& m, bool fresh = false) : map(m), fresh(fresh) {}

    /**
     * @brief Wirft einen Fehler mit dem Namen des Knotens vorn.
     * @param n      Der Knoten
     * @param status Fehlercode
     * @param text   Beschreibung
     */
    [[noreturn]] void fail(const Node& n, gtw_status status, const std::string& text) const { throw Failure(status, n.name + ": " + text); }
    /**
     * @brief Knoten zum Auswerten.
     * @param index Nummer des Knotens
     * @return Der Knoten
     * @throws Failure wenn er in der XML fehlt oder fehlerhaft ist
     */
    Node& usable(int index);

    /**
     * @brief Zugriffsrecht eines Knotens, je Aufruf zwischengespeichert.
     * @param index Nummer des Knotens
     * @return Das Recht
     */
    Access access(int index);
    /// @brief Ob ein Knoten lesbar ist. @param index Nummer des Knotens @return true bei RO und RW
    bool readable(int index) { return canRead(access(index)); }
    /// @brief Wert eines Knotens wie pIsImplemented. @param index Nummer des Knotens @return true, wenn lesbar und nicht 0
    bool flag(int index) { return readable(index) && getInt(index) != 0; }
    /// @brief Ob ein Eintrag einer Auswahl zurzeit wählbar ist. @param e Der Eintrag @return true, wenn vorhanden und verfügbar
    bool entryAvailable(const EnumEntry& e) { return (e.isImplemented < 0 || flag(e.isImplemented)) && (e.isAvailable < 0 || flag(e.isAvailable)); }

    /// @brief Wert als ganze Zahl. @param index Nummer des Knotens @return Der Wert
    int64_t getInt(int index);
    /// @brief Wert als Gleitkommazahl. @param index Nummer des Knotens @return Der Wert
    double getFloat(int index);
    /// @brief Wert von String und StringReg. @param n Der Knoten @return Der Text in UTF-8
    std::string getText(Node& n);
    /// @brief Länge eines Registers. @param n Der Knoten @return Bytes @throws Failure bei unzulässiger Länge
    size_t registerLength(Node& n);
    /**
     * @brief Inhalt eines Registers aus Kamera, Cache, Chunk- oder Event-Daten.
     * @param n      Der Knoten
     * @param length Länge des Registers
     * @return Der Inhalt, gültig für diesen Aufruf
     */
    const std::vector<unsigned char>& readRegister(Node& n, size_t length);
    /**
     * @brief Die ersten Byte eines Registers, immer von der Kamera.
     * @param n    Der Knoten
     * @param data Speicher
     * @param size Zahl der Byte
     */
    void readStart(Node& n, void* data, size_t size);

    /// @brief Grenzen für ganze Zahlen. @param index Nummer des Knotens @return Minimum, Maximum, Schrittweite
    IntRange intRange(int index);
    /// @brief Grenzen für Gleitkommazahlen. @param index Nummer des Knotens @return Minimum und Maximum
    FloatRange floatRange(int index);

    /// @brief Schreibt eine ganze Zahl. @param index Nummer des Knotens @param v Der Wert
    void setInt(int index, int64_t v);
    /// @brief Schreibt eine Gleitkommazahl. @param index Nummer des Knotens @param v Der Wert
    void setFloat(int index, double v);
    /// @brief Schreibt einen Text. @param n Der Knoten @param v Der Text
    void setText(Node& n, const std::string& v);
    /**
     * @brief Schreibt in ein Register und verwirft den Cache.
     * @param n      Der Knoten
     * @param bytes  Die Daten, dürfen kürzer sein als das Register
     * @param length Länge des ganzen Registers, für die Adresse bei pIndex
     */
    void writeRegister(Node& n, const std::vector<unsigned char>& bytes, size_t length);

    /**
     * @brief Ob der Knoten über pValue zu einem Register führt. Nur dann kann die Kamera einen Befehl zurücksetzen.
     * @param index Nummer des Knotens
     * @return true, wenn am Ende ein Register steht
     */
    bool reachesRegister(int index);

private:
    /// @brief Lage eines Werts in einem Register.
    struct Mask {
        int shift;  ///< Verschiebung des niedrigsten Bits
        int width;  ///< Zahl der Bits
    };
    /// @brief Ermittelt das Zugriffsrecht. @param n Der Knoten @return Das Recht
    Access findAccess(Node& n);
    /**
     * @brief Daten eines Chunk- oder Event-Ports.
     * @param port Der Port
     * @param data Die Daten
     * @return false, wenn es gerade keine gibt
     */
    bool attached(Node& port, Chunk& data);
    /// @brief Quelle des Werts, bei pIndex die passende. @param n Der Knoten @return Die Quelle
    Source& valueSource(Node& n);
    /// @brief Schreibt in die Quelle des Werts. @param n Der Knoten @param v Der Wert
    void storeInt(Node& n, int64_t v);
    /// @brief Adresse eines Registers. @param n Der Knoten @param length Länge, für pIndex ohne Offset @return Die Adresse
    uint64_t registerAddress(Node& n, size_t length);
    /// @brief Länge eines Ganzzahl-Registers. @param n Der Knoten @return 1 bis 8
    size_t integerLength(Node& n);
    /// @brief Länge eines Gleitkomma-Registers. @param n Der Knoten @return 4 oder 8
    size_t floatLength(Node& n);
    /// @brief Bits eines Registers, bei BigEndian vom höchstwertigen Bit an gezählt. @param n Der Knoten @return Die Lage
    Mask mask(Node& n);
    /// @brief Schreibt eine ganze Zahl in ein Register, die übrigen Bits bleiben. @param n Der Knoten @param v Der Wert
    void writeInteger(Node& n, int64_t v);
    /**
     * @brief Setzt eine Grenze aus einer Quelle. Nicht lesbare Grenzen entfallen.
     * @param s            Die Quelle
     * @param fromNode     Aufruf mit der Nummer des Knotens
     * @param fromConstant Aufruf mit der Zahl aus der XML
     */
    template <class FromNode, class FromConstant>
    void limit(const Source& s, FromNode&& fromNode, FromConstant&& fromConstant);
    /**
     * @brief Wert einer Variablen einer Formel.
     * @param n     Knoten der Formel
     * @param i     Nummer der Variablen. Über der letzten: other
     * @param other Wert von FROM oder TO bei Convertern
     * @return Der Wert
     */
    template <class T>
    T variable(Node& n, int i, T other);
    /**
     * @brief Rechnet eine Formel mit ganzen Zahlen.
     * @param n        Knoten der Formel
     * @param f        Die Formel
     * @param other    Wert von FROM oder TO
     * @param overflow Wird true bei Überlauf, darf nullptr sein
     * @return Das Ergebnis
     */
    int64_t evalInt(Node& n, const Formula& f, int64_t other, bool* overflow = nullptr);
    /**
     * @brief Rechnet eine Formel mit Gleitkommazahlen.
     * @param n     Knoten der Formel
     * @param f     Die Formel
     * @param other Wert von FROM oder TO
     * @return Das Ergebnis
     */
    double evalFloat(Node& n, const Formula& f, double other);
    /// @brief Verwirft gelesene Register und Zugriffsrechte dieses Aufrufs.
    void changed();

    NodeMap& map;  ///< Die NodeMap
    bool fresh;    ///< Am Cache vorbei lesen
    Budget budget; ///< Grenze für Tiefe und Rechenschritte
    std::map<std::tuple<int, uint64_t, size_t>, std::vector<unsigned char>> registers;  ///< Gelesene Register nach Port, Adresse, Länge
    std::unordered_map<int, Access> accessCache;  ///< Ermittelte Zugriffsrechte
};

}
