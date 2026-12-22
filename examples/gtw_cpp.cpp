/**
 * @file gtw_cpp.cpp
 * @brief Beispiel für gtw.hpp: Kameras auflisten, Einstellungen ändern, Bilder aufnehmen und speichern.
 * Aufruf: gtw_cpp [Auswahl], zum Beispiel gtw_cpp "GEV||" oder gtw_cpp "||9896"
 * Die Producer kommen aus GENICAM_GENTL64_PATH.
 */
#include "gtw.hpp"

#include <iostream>

/**
 * @brief Kameras auflisten, die erste passende öffnen, fünf Bilder aufnehmen.
 * @param argc Zahl der Argumente
 * @param argv Argumente, siehe Aufruf ohne Argumente
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int main(int argc, char** argv) {
    try {
        const std::string selector = argc > 1 ? argv[1] : "";
        for (const auto& c : gtw::list(selector))
            std::cout << c.model << " (" << c.serial << ") über " << std::filesystem::path(c.producer).filename().string() << "\n";

        gtw::Camera cam = gtw::open(selector);
        std::cout << "Geöffnet: " << cam.info().model << ", Belichtung " << static_cast<double>(cam["ExposureTime"]) << " us\n";

        const std::string format = cam["PixelFormat"];
        for (int i = 0; i < 5; ++i) {
            gtw::Image img = cam.grab();
            // Grauwerte und Bayer lassen sich entpacken, Farbformate wie RGB8 nicht
            const bool gray = img.pixelFormat() >> 24 == 0x01;
            std::cout << "Bild " << img.frameId() << ": " << img.width() << " x " << img.height();
            if (gray) std::cout << ", Mittelwert " << img.mean();
            std::cout << (img.incomplete() ? ", unvollständig" : "") << "\n";
            if (i == 4) gray ? img.savePgm("gtw_cpp.pgm") : img.saveRaw("gtw_cpp.raw");
        }
        cam.stop();
        std::cout << "Letztes Bild in gtw_cpp.pgm oder gtw_cpp.raw (" << format << ")\n";
        return 0;
    } catch (const gtw::Error& e) {
        std::cerr << "FEHLER " << e.status() << ": " << e.what() << "\n";
        return 1;
    }
}
