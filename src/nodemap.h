/**
 * @file nodemap.h
 * @brief Eigener Interpreter für die GenICam-XML: übersetzt Feature-Namen in Registerzugriffe.
 *
 * Kennt den Producer nicht, sondern nur Lesen und Schreiben ab einer Adresse. Aufbau nach dem GenICam-Standard 2.1.1.
 * Ohne NodeMap::setCache() liest jeder Aufruf die Register neu.
 */
#pragma once

#include "chunks.h"
#include "formula.h"
#include "registercache.h"

#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace gtwlib {

/// @brief Zugang zu den Registern eines Ports.
struct RegisterPort {
    std::function<void(uint64_t address, void* data, size_t size)> read;         ///< Liest genau size Byte
    std::function<void(uint64_t address, const void* data, size_t size)> write;  ///< Schreibt genau size Byte
    bool readOnly = false;                    ///< Kamera nur lesend geöffnet
    std::atomic<uint64_t>* writes = nullptr;  ///< Zähler der Schreibzugriffe, write muss ihn danach erhöhen. nullptr: eigener Zähler
    std::function<int64_t()> now;             ///< Zeit in Millisekunden, nur für Tests
};

/// @brief Knotentypen der XML.
enum class NodeType : uint8_t {
    missing,        ///< Wird verwendet, steht aber nicht in der XML
    unsupported,    ///< Unbekannter Knotentyp
    category,       ///< Category
    integer,        ///< Integer
    intReg,         ///< IntReg
    maskedIntReg,   ///< MaskedIntReg, auch aus StructEntry
    floatNode,      ///< Float
    floatReg,       ///< FloatReg
    boolean,        ///< Boolean
    command,        ///< Command
    enumeration,    ///< Enumeration
    string,         ///< String
    stringReg,      ///< StringReg
    rawRegister,    ///< Register
    port,           ///< Port
    intSwissKnife,  ///< IntSwissKnife
    swissKnife,     ///< SwissKnife
    intConverter,   ///< IntConverter
    converter       ///< Converter
};

/// @brief Zugriffsrecht eines Knotens, Reihenfolge wie #gtw_feature_access.
enum class Access : uint8_t {
    notImplemented,  ///< Gibt es nicht
    notAvailable,    ///< Zurzeit nicht verfügbar
    writeOnly,       ///< Nur schreiben
    readOnly,        ///< Nur lesen
    readWrite        ///< Lesen und schreiben
};
/// @brief Ob lesbar. @param a Das Recht @return true bei readOnly und readWrite
inline bool canRead(Access a) { return a == Access::readOnly || a == Access::readWrite; }
/// @brief Ob schreibbar. @param a Das Recht @return true bei writeOnly und readWrite
inline bool canWrite(Access a) { return a == Access::writeOnly || a == Access::readWrite; }

/// @brief Wert, der entweder fest in der XML steht oder aus einem anderen Knoten kommt.
struct Source {
    /// @brief Herkunft.
    enum class Kind : uint8_t {
        none,      ///< Keine Angabe
        constant,  ///< Zahl aus der XML
        node       ///< Wert eines Knotens
    } kind = Kind::none;  ///< Herkunft
    int node = -1;        ///< Bei node die Nummer des Knotens
    Number constant;      ///< Bei constant die Zahl, auch der Wert freier Variablen
    /// @brief Ob es eine Angabe gibt. @return false bei none
    explicit operator bool() const { return kind != Kind::none; }
};

/// @brief Ein Eintrag einer Enumeration.
struct EnumEntry {
    std::string name;         ///< Name, bei Symbolic dieser
    std::string displayName;  ///< Anzeigename
    int64_t value = 0;        ///< Zahlenwert
    double numeric = 0;       ///< NumericValue, ohne Angabe gleich value
    int isImplemented = -1;   ///< Knoten aus pIsImplemented oder -1
    int isAvailable = -1;     ///< Knoten aus pIsAvailable oder -1
};

/// @brief Ein Knoten der XML mit allen Angaben, die diese Bibliothek auswertet.
struct Node {
    std::string name;         ///< Name
    std::string displayName;  ///< DisplayName
    std::string toolTip;      ///< ToolTip
    std::string description;  ///< Description
    std::string unit;         ///< Unit
    NodeType type = NodeType::missing;  ///< Typ
    std::string problem;      ///< Nicht leer: Der Knoten ist nicht verwendbar, Grund
    uint8_t visibility = 0;      ///< 0 Beginner, 1 Expert, 2 Guru, 3 Invisible
    uint8_t representation = 0;  ///< Reihenfolge wie GTW_REPRESENTATION_*
    int isImplemented = -1;   ///< pIsImplemented oder -1
    int isAvailable = -1;     ///< pIsAvailable oder -1
    int isLocked = -1;        ///< pIsLocked oder -1
    bool imposedRead = true;   ///< ImposedAccessMode erlaubt Lesen
    bool imposedWrite = true;  ///< ImposedAccessMode erlaubt Schreiben

    /// @name Werte: Integer, Float, Boolean, Enumeration, Command, String, Converter
    /// @{
    Source value;                   ///< Value oder pValue, bei pIndex ValueDefault
    std::vector<int> copiesBefore;  ///< pValueCopy vor pValue
    std::vector<int> copiesAfter;   ///< pValueCopy nach pValue
    int index = -1;                 ///< pIndex
    std::map<int64_t, Source> indexed;  ///< ValueIndexed und pValueIndexed
    Source minimum;                 ///< Min oder pMin
    Source maximum;                 ///< Max oder pMax
    Source increment;               ///< Inc oder pInc
    std::vector<int64_t> validValues;  ///< ValidValueSet
    std::string text;               ///< String mit Value
    int64_t onValue = 1;            ///< Boolean: Wert für true
    int64_t offValue = 0;           ///< Boolean: Wert für false
    Source commandValue;            ///< CommandValue oder pCommandValue
    std::vector<EnumEntry> entries; ///< Einträge einer Enumeration
    /// @}

    /// @brief Ein Teil der Registeradresse, alle Teile werden addiert.
    struct AddressPart {
        Source base;           ///< Address, pAddress oder eingebettetes IntSwissKnife
        bool isIndex = false;  ///< pIndex: base * offset, ohne offset die Länge des Registers
        Source offset;         ///< Offset oder pOffset bei pIndex
    };
    /// @name Register
    /// @{
    std::vector<AddressPart> address;  ///< Teile der Adresse
    Source length;             ///< Length oder pLength
    int port = -1;             ///< pPort
    bool readable = true;      ///< AccessMode erlaubt Lesen
    bool writable = false;     ///< AccessMode erlaubt Schreiben
    bool bigEndian = false;    ///< Endianess
    bool isSigned = false;     ///< Sign
    bool cachable = true;      ///< Cachable ist nicht NoCache
    int64_t pollingTime = 0;   ///< PollingTime in ms, 0 ohne Angabe
    int lsb = -1;              ///< LSB oder Bit
    int msb = -1;              ///< MSB oder Bit
    /// @}

    /// @brief Eine Variable einer Formel.
    struct Variable {
        std::string name;  ///< Name in der Formel
        int node = -1;     ///< Knoten
        /// @brief Welcher Wert des Knotens.
        enum class Member : uint8_t {
            value,      ///< Name
            minimum,    ///< Name.Min
            maximum,    ///< Name.Max
            increment,  ///< Name.Inc
            entry       ///< Name.Entry.Eintrag
        } member = Member::value;  ///< Welcher Wert
        std::string entry;  ///< Bei entry der Name des Eintrags
    };
    /// @name Formeln
    /// @{
    std::vector<Variable> variables;  ///< pVariable
    Formula formula;      ///< Formula bei SwissKnife, sonst FormulaFrom
    Formula formulaTo;    ///< FormulaTo bei Convertern
    /// @}

    std::vector<int> features;  ///< pFeature einer Category
    std::vector<int> selected;  ///< pSelected

    /// @brief Art eines Ports.
    enum class PortKind : uint8_t {
        device,  ///< Register der Kamera
        chunk,   ///< Chunk-Daten eines Bilds
        event    ///< Daten eines Events
    } portKind = PortKind::device;  ///< Art
    Source portId;  ///< Bei Ports: ChunkID oder EventID
};

/// @brief Grenzen für ganze Zahlen.
struct IntRange {
    int64_t min;  ///< Kleinster Wert
    int64_t max;  ///< Größter Wert
    int64_t inc;  ///< Schrittweite
};
/// @brief Grenzen für Gleitkommazahlen.
struct FloatRange {
    double min;  ///< Kleinster Wert, ohne Grenze -unendlich
    double max;  ///< Größter Wert, ohne Grenze +unendlich
};

/// @brief Ein Feature im Kategorienbaum.
struct Feature {
    int node;      ///< Nummer des Knotens
    int category;  ///< Nummer der Kategorie
};

/// @brief Eine Kategorie im Baum.
struct Category {
    int node;    ///< Nummer des Knotens
    int parent;  ///< Nummer der übergeordneten Kategorie, -1 direkt unter der Wurzel
};

/**
 * @brief Alle Knoten einer XML und ihre Auswertung.
 *
 * Die öffentlichen Funktionen prüfen Typ und Zugriffsrecht des angesprochenen Knotens und werfen Failure mit einem
 * passenden Fehlercode. Nicht threadsicher, Module sperrt den Zugriff.
 */
class NodeMap {
public:
    /**
     * @brief Liest die XML ein.
     * @param xml  Die XML
     * @param port Zugang zu den Registern
     * @throws Failure wenn die XML als Ganzes unbrauchbar ist
     */
    NodeMap(const std::string& xml, RegisterPort port);

    /// @brief Nummer eines Knotens. @param name Der Name @return Die Nummer @throws Failure wenn es ihn nicht gibt
    int find(const std::string& name) const;
    /// @brief Ein Knoten. @param n Nummer @return Der Knoten
    const Node& node(int n) const { return nodes[static_cast<size_t>(n)]; }
    /// @brief Features in der Reihenfolge des Kategorienbaums. @return Die Features
    const std::vector<Feature>& features() const { return featureList; }
    /// @brief Kategorien in der Reihenfolge des Baums, ohne die Wurzel. @return Die Kategorien
    const std::vector<Category>& categories() const { return categoryList; }
    /// @brief Kategorie eines Features. @param n Nummer @return Nummer der Kategorie oder -1
    int categoryOf(int n) const;

    /// @brief Zugriffsrecht. @param n Nummer @return Das Recht
    Access access(int n);
    /// @brief Grenzen für ganze Zahlen. @param n Nummer @return Die Grenzen
    IntRange intRange(int n);
    /// @brief Grenzen für Gleitkommazahlen. @param n Nummer @return Die Grenzen
    FloatRange floatRange(int n);

    /// @brief Liest eine ganze Zahl, auch den Wert einer Auswahl. @param n Nummer @return Der Wert
    int64_t getInt(int n);
    /// @brief Liest eine Zahl. @param n Nummer @return Der Wert
    double getFloat(int n);
    /// @brief Liest einen Boolean. @param n Nummer @return Der Wert
    bool getBool(int n);
    /// @brief Liest jeden Werttyp als Text. @param n Nummer @return Der Text
    std::string getString(int n);
    /// @brief Länge eines Registers. @param n Nummer @return Bytes
    size_t dataLength(int n);
    /// @brief Liest ein ganzes Register. @param n Nummer @param data Speicher @param size Länge laut dataLength()
    void getData(int n, void* data, size_t size);

    /// @brief Schreibt eine ganze Zahl nach Prüfung der Grenzen. @param n Nummer @param value Der Wert
    void setInt(int n, int64_t value);
    /// @brief Schreibt eine Gleitkommazahl nach Prüfung der Grenzen. @param n Nummer @param value Der Wert
    void setFloat(int n, double value);
    /// @brief Schreibt einen Boolean. @param n Nummer @param value Der Wert
    void setBool(int n, bool value);
    /// @brief Schreibt jeden Werttyp als Text. @param n Nummer @param value Der Text, bei Auswahlen der Name
    void setString(int n, const std::string& value);
    /// @brief Schreibt Rohdaten ab Anfang des Registers. @param n Nummer @param data Die Daten @param size Höchstens dataLength()
    void setData(int n, const void* data, size_t size);

    /// @brief Führt einen Befehl aus. @param n Nummer @return Der geschriebene Wert, für isDone()
    int64_t execute(int n);
    /**
     * @brief Ob ein Befehl fertig ist. Liest am Cache vorbei und verwirft ihn danach.
     * @param n       Nummer
     * @param written Ergebnis von execute()
     * @return true auch dann, wenn sich das Ende nicht feststellen lässt
     */
    bool isDone(int n, int64_t written);
    /// @brief Ob ein Eintrag zurzeit wählbar ist. @param entry Der Eintrag @return true, wenn vorhanden und verfügbar
    bool entryAvailable(const EnumEntry& entry);

    /**
     * @brief Registerinhalte höchstens so lange wiederverwenden. Verwirft auch alles bisher Gespeicherte.
     * @param maxAgeMs Höchstalter, 0 schaltet ab
     */
    void setCache(uint32_t maxAgeMs) { cache.setMaxAge(maxAgeMs); }

    /// @brief Die ersten Byte eines Registers. @param n Nummer @param data Speicher @param size Zahl der Byte
    void getStart(int n, void* data, size_t size);

    /// @brief Solange das Objekt lebt, beziehen sich Chunk-Features auf diese Daten.
    class ChunkScope {
    public:
        /// @brief Hängt die Chunks an. @param m Die NodeMap @param c Die Chunks, müssen länger leben als das Objekt
        ChunkScope(NodeMap& m, const std::vector<Chunk>& c) : map(m) { map.chunks = &c; }
        /// @brief Löst die Chunks wieder.
        ~ChunkScope() { map.chunks = nullptr; }
        ChunkScope(const ChunkScope&) = delete;
        ChunkScope& operator=(const ChunkScope&) = delete;

    private:
        NodeMap& map;  ///< Die NodeMap
    };
    /**
     * @brief Event-Features zeigen danach diese Daten, bis das nächste Event mit derselben Nummer kommt.
     * @param id   EventID
     * @param data Daten des Events
     */
    void attachEvent(uint64_t id, std::vector<unsigned char> data) { events[id] = std::move(data); }

private:
    friend class NodeParser;
    friend class Evaluator;
    /// @brief Ein Knoten zum Ändern. @param n Nummer @return Der Knoten
    Node& at(int n) { return nodes[static_cast<size_t>(n)]; }
    /// @brief Ermittelt die Features aus dem Kategorienbaum ab Root.
    void collectFeatures();

    /// @brief Zählt einen Schreibzugriff und verwirft damit den Cache aller Module.
    void written() { ++*writes; }

    RegisterPort port;                    ///< Zugang zu den Registern
    std::atomic<uint64_t> ownWrites{0};   ///< Zähler, wenn port keinen hat
    std::atomic<uint64_t>* const writes;  ///< Zähler der Schreibzugriffe
    RegisterCache cache;                  ///< Gespeicherte Registerinhalte
    std::vector<Node> nodes;              ///< Alle Knoten
    std::unordered_map<std::string, int> names;  ///< Nummer über den Namen
    std::vector<Feature> featureList;     ///< Features im Kategorienbaum
    std::vector<Category> categoryList;   ///< Kategorien ohne die Wurzel
    const std::vector<Chunk>* chunks = nullptr;  ///< Chunks des Bilds, um das es gerade geht
    std::map<uint64_t, std::vector<unsigned char>> events;  ///< Daten des letzten Events je Nummer
};

}
