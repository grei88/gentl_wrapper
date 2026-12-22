cmake_minimum_required(VERSION 3.21)
project(gentl_wrapper VERSION 1.8.1 LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "gentl_wrapper unterstützt nur 64 Bit (x86-64)")
endif()

# Als Teilprojekt gelten die Einstellungen des einbindenden Projekts.
if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "MSVC-Laufzeit, Voreinstellung statisch")
endif()
option(GTW_BUILD_EXAMPLES "Beispiele bauen" ${PROJECT_IS_TOP_LEVEL})
option(GTW_BUILD_TESTS "Tests bauen" ${PROJECT_IS_TOP_LEVEL})
option(GTW_BUILD_SHARED "gtw.dll (libgtw.so) und Python-Paket bauen" ${PROJECT_IS_TOP_LEVEL})
option(GTW_INSTALL "Installation einrichten" ${PROJECT_IS_TOP_LEVEL})
set(GTW_EMVA_HEADER "" CACHE FILEPATH "Optional: Original-Header GenTL_v1_5.h, gegen den src/gentl_abi.h geprüft wird")
set(GTW_MINGW_CXX "" CACHE FILEPATH "Optional, nur Windows: g++.exe von MinGW (64 Bit), mit dem gtw.hpp und GTW_DYNAMIC geprüft werden")

function(gtw_options target)
  set_target_properties(${target} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
                        C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive-)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra)
  endif()
  # Nur beim Entwickeln: Neue Compiler mit neuen Warnungen sollen fremde Projekte nicht anhalten.
  if(PROJECT_IS_TOP_LEVEL)
    target_compile_options(${target} PRIVATE $<IF:$<BOOL:${MSVC}>,/WX,-Werror>)
  endif()
endfunction()

find_package(Threads REQUIRED)

add_library(gentl_wrapper STATIC
  include/gentl_wrapper.h
  include/gtw.hpp
  src/api.cpp
  src/camerafile.cpp src/camerafile.h
  src/chunks.cpp src/chunks.h
  src/error.cpp src/error.h
  src/fetch.h
  src/evaluator.cpp src/evaluator.h
  src/events.cpp src/events.h
  src/formula.cpp src/formula.h
  src/gentl_abi.h
  src/library.cpp src/library.h
  src/module.cpp src/module.h
  src/nodemap.cpp src/nodemap.h
  src/nodeparser.cpp src/nodeparser.h
  src/producer.cpp src/producer.h
  src/registercache.h
  src/stream.cpp src/stream.h
  src/text.cpp src/text.h
  src/unzip.c src/unzip.h
  src/xmlsource.cpp src/xmlsource.h)
gtw_options(gentl_wrapper)
set_target_properties(gentl_wrapper PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden)
# Fremdcode: Warnungen nicht als eigene behandeln.
set_source_files_properties(src/unzip.c PROPERTIES COMPILE_OPTIONS "$<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>")
# Beide Laufzeit-Varianten und Debug sollen nebeneinander in einem Verzeichnis liegen können.
if(MSVC AND (NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY OR CMAKE_MSVC_RUNTIME_LIBRARY MATCHES "DLL"))
  set_target_properties(gentl_wrapper PROPERTIES OUTPUT_NAME gentl_wrapper_md)
endif()
set_target_properties(gentl_wrapper PROPERTIES DEBUG_POSTFIX _debug)
target_include_directories(gentl_wrapper PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_include_directories(gentl_wrapper SYSTEM PRIVATE third_party/miniz third_party/pugixml)
target_link_libraries(gentl_wrapper PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
if(NOT MSVC)
  # Reine C-Programme linkt gcc statt g++, dort fehlt die C++-Laufzeit. Statisch, damit keine Abhängigkeit dazukommt.
  target_link_libraries(gentl_wrapper INTERFACE $<$<LINK_LANGUAGE:C>:-l:libstdc++.a> m)
  target_link_options(gentl_wrapper INTERFACE $<$<LINK_LANGUAGE:C>:-static-libgcc>)
endif()
add_library(gentl_wrapper::gentl_wrapper ALIAS gentl_wrapper)

# Dieselbe C-API als DLL, für Python und andere Sprachen. Sie heißt gtw, damit ihre Importbibliothek nicht mit der
# statischen Bibliothek zusammenfällt und "-lgentl_wrapper" unter Linux weiter die statische nimmt.
if(GTW_BUILD_SHARED)
  # api.cpp noch einmal übersetzen, damit die Funktionen unter Linux sichtbar sind. Der Rest kommt aus der statischen Bibliothek.
  add_library(gtw_shared SHARED src/api.cpp)
  gtw_options(gtw_shared)
  target_link_libraries(gtw_shared PRIVATE gentl_wrapper)
  set_target_properties(gtw_shared PROPERTIES OUTPUT_NAME gtw)
  if(MSVC)
    target_sources(gtw_shared PRIVATE python/gtw.def)
  else()
    target_link_options(gtw_shared PRIVATE -static-libstdc++ -static-libgcc -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/python/libgtw.map)
    set_target_properties(gtw_shared PROPERTIES LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/python/libgtw.map)
  endif()

  # Fertiges Paket: als Ordner verwendbar oder mit "pip install <Ordner>" zu installieren
  configure_file(python/pyproject.toml.in pyproject.toml @ONLY)
  set(python_dir ${CMAKE_CURRENT_BINARY_DIR}/python/$<CONFIG>)
  add_custom_target(gtw_python ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory ${python_dir}/gtw ${python_dir}/licenses
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/python/gtw/__init__.py $<TARGET_FILE:gtw_shared> ${python_dir}/gtw
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/python/setup.py ${CMAKE_CURRENT_BINARY_DIR}/pyproject.toml ${python_dir}
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE ${python_dir}/licenses/LICENSE
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz/LICENSE ${python_dir}/licenses/miniz-LICENSE
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/third_party/pugixml/LICENSE.md ${python_dir}/licenses/pugixml-LICENSE.md
    VERBATIM)
  add_dependencies(gtw_python gtw_shared)
endif()

if(GTW_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  set(package_dir ${CMAKE_INSTALL_LIBDIR}/cmake/gentl_wrapper)
  install(TARGETS gentl_wrapper EXPORT gentl_wrapperTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
  install(FILES include/gentl_wrapper.h include/gtw.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  if(GTW_BUILD_SHARED)
    install(TARGETS gtw_shared RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
  endif()
  install(EXPORT gentl_wrapperTargets NAMESPACE gentl_wrapper:: DESTINATION ${package_dir})
  configure_package_config_file(cmake/gentl_wrapperConfig.cmake.in gentl_wrapperConfig.cmake INSTALL_DESTINATION ${package_dir})
  write_basic_package_version_file(gentl_wrapperConfigVersion.cmake COMPATIBILITY SameMajorVersion)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/gentl_wrapperConfig.cmake ${CMAKE_CURRENT_BINARY_DIR}/gentl_wrapperConfigVersion.cmake DESTINATION ${package_dir})
  # Die MIT-Lizenzen verlangen, dass die Texte mitgeliefert werden.
  install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/gentl_wrapper/licenses)
  install(FILES third_party/miniz/LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/gentl_wrapper/licenses RENAME miniz-LICENSE)
  install(FILES third_party/pugixml/LICENSE.md DESTINATION ${CMAKE_INSTALL_DATADIR}/gentl_wrapper/licenses RENAME pugixml-LICENSE.md)
endif()

if(GTW_BUILD_EXAMPLES)
  add_executable(gtw_cpp examples/gtw_cpp.cpp)
  gtw_options(gtw_cpp)
  target_link_libraries(gtw_cpp PRIVATE gentl_wrapper)
  foreach(example gtw_list gtw_feature gtw_grab gtw_events gtw_file)
    add_executable(${example} examples/${example}.c)
    gtw_options(${example})
    target_link_libraries(${example} PRIVATE gentl_wrapper)
    if(NOT MSVC)
      # C-Programm: die C++-Laufzeit kommt statisch aus der Bibliothek.
      set_target_properties(${example} PROPERTIES LINKER_LANGUAGE CXX)
      target_link_options(${example} PRIVATE -static-libstdc++ -static-libgcc)
    endif()
  endforeach()
endif()

if(GTW_BUILD_TESTS)
  enable_testing()

  add_library(mock_producer MODULE tests/mock_producer.cpp tests/mock_producer.h)
  gtw_options(mock_producer)
  target_include_directories(mock_producer PRIVATE src)
  set_target_properties(mock_producer PROPERTIES PREFIX "" SUFFIX ".cti" CXX_VISIBILITY_PRESET hidden)

  add_executable(test_internal tests/test_internal.cpp tests/check.h)
  gtw_options(test_internal)
  target_include_directories(test_internal PRIVATE src)
  target_link_libraries(test_internal PRIVATE gentl_wrapper)
  add_test(NAME internal COMMAND test_internal)

  add_executable(test_nodemap tests/test_nodemap.cpp tests/check.h)
  gtw_options(test_nodemap)
  target_include_directories(test_nodemap PRIVATE src)
  target_link_libraries(test_nodemap PRIVATE gentl_wrapper)
  add_test(NAME nodemap COMMAND test_nodemap)

  add_executable(test_header tests/test_header.c)
  gtw_options(test_header)
  target_link_libraries(test_header PRIVATE gentl_wrapper)
  if(NOT MSVC)
    target_compile_options(test_header PRIVATE -Wpedantic -Wstrict-prototypes)
  endif()
  add_test(NAME header COMMAND test_header)

  add_executable(test_hpp tests/test_hpp.cpp tests/check.h)
  gtw_options(test_hpp)
  target_link_libraries(test_hpp PRIVATE gentl_wrapper)
  add_test(NAME hpp COMMAND test_hpp $<TARGET_FILE:mock_producer>)

  add_executable(test_api tests/test_api.cpp tests/check.h)
  gtw_options(test_api)
  target_include_directories(test_api PRIVATE src)
  target_link_libraries(test_api PRIVATE gentl_wrapper)
  add_test(NAME api COMMAND test_api $<TARGET_FILE:mock_producer>)

  if(GTW_BUILD_SHARED)
    # Bewusst nur das Include-Verzeichnis, nicht die Bibliothek. Eigener Ordner, damit gtw.dll dort nicht von selbst gefunden wird.
    add_executable(test_dynamic tests/test_dynamic.cpp tests/check.h)
    gtw_options(test_dynamic)
    target_compile_definitions(test_dynamic PRIVATE GTW_DYNAMIC)
    target_include_directories(test_dynamic PRIVATE include)
    target_link_libraries(test_dynamic PRIVATE ${CMAKE_DL_LIBS})
    set_target_properties(test_dynamic PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/dynamic/$<CONFIG>)
    add_test(NAME dynamic COMMAND test_dynamic $<TARGET_FILE:mock_producer> $<TARGET_FILE:gtw_shared>)

    if(GTW_MINGW_CXX)
      set(mingw_test ${CMAKE_CURRENT_BINARY_DIR}/dynamic/test_mingw.exe)
      add_custom_command(OUTPUT ${mingw_test}
        COMMAND ${GTW_MINGW_CXX} -std=c++17 -Wall -Wextra -Werror -DGTW_DYNAMIC -I${CMAKE_CURRENT_SOURCE_DIR}/include
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_dynamic.cpp -static -o ${mingw_test}
        DEPENDS tests/test_dynamic.cpp tests/check.h include/gtw.hpp include/gentl_wrapper.h VERBATIM)
      add_custom_target(test_mingw ALL DEPENDS ${mingw_test})
      add_test(NAME mingw COMMAND ${mingw_test} $<TARGET_FILE:mock_producer> $<TARGET_FILE:gtw_shared>)
    endif()

    find_package(Python3 3.9 COMPONENTS Interpreter)
    if(Python3_FOUND)
      add_test(NAME python COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_python.py ${python_dir} $<TARGET_FILE:mock_producer>)
    else()
      message(STATUS "Python ab 3.9 nicht gefunden, der Test des Python-Moduls entfällt")
    endif()
  endif()

  if(GTW_EMVA_HEADER)
    get_filename_component(GTW_EMVA_DIR "${GTW_EMVA_HEADER}" DIRECTORY)
    get_filename_component(GTW_EMVA_NAME "${GTW_EMVA_HEADER}" NAME)
    add_executable(test_abi tests/test_abi.cpp)
    gtw_options(test_abi)
    target_compile_definitions(test_abi PRIVATE GTW_EMVA_HEADER="${GTW_EMVA_NAME}")
    target_include_directories(test_abi PRIVATE src)
    target_include_directories(test_abi SYSTEM PRIVATE "${GTW_EMVA_DIR}")
    add_test(NAME abi COMMAND test_abi)
  endif()

  # Installieren, von einem eigenständigen C-Projekt aus verwenden, Abhängigkeiten prüfen
  if(GTW_INSTALL)
    add_test(NAME package COMMAND ${CMAKE_COMMAND} -DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
             -DCONFIG=$<CONFIG> -DGENERATOR=${CMAKE_GENERATOR} -DPLATFORM=${CMAKE_GENERATOR_PLATFORM} -DRUNTIME=${CMAKE_MSVC_RUNTIME_LIBRARY}
             -DLINKER=${CMAKE_LINKER} -DMOCK=$<TARGET_FILE:mock_producer> -DC_FLAGS=${CMAKE_C_FLAGS}
             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/package.cmake)
  endif()

  # Hängt ein Test, zum Beispiel an einem Dialog der Debug-Laufzeit, soll das als Fehler enden.
  get_property(all_tests DIRECTORY PROPERTY TESTS)
  set_tests_properties(${all_tests} PROPERTIES TIMEOUT 120)
  # Eigener Ordner für temporäre Dateien, sonst stören sich gleichzeitig laufende Tests mehrerer Varianten.
  foreach(config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/test_temp/${config})
  endforeach()
  set(test_temp ${CMAKE_CURRENT_BINARY_DIR}/test_temp/$<CONFIG>)
  set_tests_properties(internal hpp PROPERTIES ENVIRONMENT "TMP=${test_temp};TEMP=${test_temp};TMPDIR=${test_temp}")
endif()
