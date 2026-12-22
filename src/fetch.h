/**
 * @file fetch.h
 * @brief Texte vom Producer holen.
 */
#pragma once

#include "gentl_abi.h"

#include <string>
#include <vector>

namespace gtwlib {

/**
 * @brief Zweistufige Abfrage eines Texts: erst die Größe, dann der Wert.
 * @param get Aufruf des Producers mit (char* Puffer, size_t* Größe)
 * @param out Der Text, leer bei einem Fehler
 * @return Ergebnis des Producers, errInvalidValue bei mehr als 1 MB
 */
template <class F>
gentl::Error fetchText(F&& get, std::string& out) {
    using namespace gentl;
    out.clear();
    size_t size = 0;
    Error rc = get(nullptr, &size);
    if (rc != errSuccess || size == 0) return rc;
    if (size > (1u << 20)) return errInvalidValue;
    std::vector<char> buffer(size + 1, '\0');  // + 1, falls der Producer die 0 vergisst
    rc = get(buffer.data(), &size);
    if (rc == errSuccess) out = buffer.data();
    return rc;
}

}
