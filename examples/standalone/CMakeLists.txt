# Vorlage für ein eigenes C-Programm mit installierter Bibliothek:
#   cmake -S . -B build -DCMAKE_PREFIX_PATH=<Installationsverzeichnis>
cmake_minimum_required(VERSION 3.21)

# Nur MSVC: muss zur Variante der Bibliothek passen. Voreinstellung ist die statische Laufzeit (/MT).
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

project(first_image LANGUAGES C)

find_package(gentl_wrapper 1.0 REQUIRED)
add_executable(first_image main.c)
target_link_libraries(first_image PRIVATE gentl_wrapper::gentl_wrapper)
