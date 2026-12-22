// Steuerung des Mock-Producers. Der Test lädt dieselbe Datei wie die Bibliothek und holt sich den Zeiger über MockGet.
#pragma once

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

/**
 * @brief Einstellungen und Beobachtungen des Mock-Producers.
 *
 * Nur feste Felder, keine std::string oder std::vector: Test und .cti haben jeweils ihre eigene Laufzeit mit eigenem Speicher.
 */
struct Mock {
    // Einstellungen
    int initResult = 0;  ///< Ergebnis von GCInitLib
    int tlOpenResult = 0;  ///< Ergebnis von TLOpen
    int openDeviceResult = 0;  ///< Ergebnis von IFOpenDevice
    int badInterface = -1;  ///< Index, dessen Öffnen scheitert
    bool allInterfacesBad = false;  ///< Kein Interface lässt sich öffnen
    bool legacyUrl = false;  ///< GCGetNumPortURLs meldet "nicht implementiert"
    bool shortRead = false;  ///< GCReadPort liefert ein Byte zu wenig
    char urls[4][256] = {};  ///< URLs der XML der Kamera
    uint32_t urlCount = 0;  ///< Zahl der URLs
    unsigned char memory[65536] = {};  ///< Register ab Adresse 0
    size_t memorySize = 0;  ///< Belegte Länge von memory

    /// @brief Setzt die URLs. @param list Höchstens vier URLs
    void setUrls(std::initializer_list<const char*> list) {
        urlCount = 0;
        for (const char* url : list) std::snprintf(urls[urlCount++], sizeof urls[0], "%s", url);
    }
    /// @brief Füllt den Speicher: Nullen, danach der Text. @param zeros Zahl der Nullen @param text Der Text
    void setMemory(size_t zeros, const std::string& text) {
        std::memset(memory, 0, sizeof memory);
        std::memcpy(memory + zeros, text.data(), text.size());
        memorySize = zeros + text.size();
    }

    // Gemeinsamer Speicher der Module System, Interface, Device und Stream: 16 Byte Register, danach die XML
    unsigned char moduleMemory[4096] = {};  ///< Speicher der Module System, Interface, Device und Stream: 16 Byte Register, danach die XML
    size_t moduleXmlSize = 0;  ///< 0: keine XML
    std::atomic<int> moduleWrites{0};  ///< Schreibzugriffe auf die Module
    /// @brief Setzt die XML der Module. @param xml Die XML
    void setModuleXml(const std::string& xml) {
        std::memset(moduleMemory, 0, sizeof moduleMemory);
        std::memcpy(moduleMemory + 16, xml.data(), xml.size());
        moduleXmlSize = xml.size();
    }

    // Datenstrom
    bool noAlloc = false;  ///< DSAllocAndAnnounceBuffer meldet "nicht implementiert"
    bool fewInfos = false;  ///< je Bild nur die nötigsten Angaben
    int startResult = 0;  ///< Ergebnis von DSStartAcquisition
    int queueResult = 0;  ///< Ergebnis von DSQueueBuffer
    std::atomic<int> framesToSend{0};  ///< so viele Bilder kommen noch, -1 = ohne Ende
    std::atomic<int> skipIds{0};  ///< überspringt einmalig so viele Bildnummern
    uint64_t firstId = 1;  ///< Erste Bildnummer
    bool incomplete = false;  ///< Bilder als unvollständig melden

    // Chunks: 32 Byte Bild, dahinter Chunk 7 mit der Bildnummer, je mit Nummer und Länge am Ende
    bool chunks = false;  ///< Bilder mit Chunks: 32 Byte Bild, dahinter Chunk 7 mit der Bildnummer
    bool noChunkFunction = false;  ///< DSGetBufferChunkData meldet "nicht implementiert"
    bool badChunk = false;  ///< der Producer nennt einen Chunk außerhalb des Buffers

    // Events der Kamera: Daten sind 2 Byte Nummer und 4 Byte Zähler
    std::atomic<int> eventsToSend{0};  ///< So viele Events kommen noch. Daten: 2 Byte Nummer, 4 Byte Zähler
    uint64_t eventId = 0x9002;  ///< Nummer der Events
    bool eventIdAsText = false;  ///< Nummer nur als Text über EVENT_DATA_ID
    std::atomic<int> deviceEvents{0};  ///< angemeldete Events

    // Dateien in der Kamera, gesteuert über Register ab Adresse 0, siehe fileOperation in mock_producer.cpp
    bool fileAccess = false;  ///< Dateizugriff über Register ab Adresse 0, siehe fileOperation in mock_producer.cpp
    unsigned char file[1000] = {};  ///< Inhalt der Datei
    size_t fileSize = 0;  ///< Größe der Datei
    bool fileOpen = false;  ///< Datei ist offen
    int fileLimit = 1000;  ///< so viel passt in die Datei
    bool closeFails = false;  ///< Schließen scheitert
    int fileOperations = 0;  ///< Zahl der Dateioperationen

    // Beobachtungen
    std::atomic<int> streams{0};  ///< Offene Datenströme
    std::atomic<int> events{0};  ///< Angemeldete Events für neue Bilder
    std::atomic<int> buffers{0};  ///< Angemeldete Buffer
    std::atomic<int> acquiring{0};  ///< Laufende Aufnahmen
    std::atomic<int> inits{0};  ///< Aufrufe von GCInitLib
    std::atomic<int> closes{0};  ///< Aufrufe von GCCloseLib
    std::atomic<int> systems{0};  ///< Offene Systeme
    std::atomic<int> interfaces{0};  ///< Offene Interfaces
    std::atomic<int> devices{0};  ///< Offene Kameras
    std::atomic<int> misuse{0};  ///< Falsche Aufrufe, zum Beispiel ungültige Handles
    int lastAccess = 0;  ///< Zugriffsart beim letzten IFOpenDevice
    char lastDevice[64] = "";  ///< Interface und Kamera beim letzten IFOpenDevice
};
