/**
 * @file check.h
 * @brief Kleines Prüfmakro für die Tests.
 */
#pragma once

#include <cstdio>

/// @brief Zahl der fehlgeschlagenen Prüfungen.
inline int failures = 0;

/// @brief Prüft eine Bedingung und meldet Datei und Zeile, wenn sie nicht gilt.
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            ++failures; \
            std::printf("%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        } \
    } while (0)
