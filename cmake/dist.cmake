# Erzeugt den eingecheckten Ordner dist/ neu. Aufruf im Hauptverzeichnis, nur unter Windows: cmake -P cmake/dist.cmake
cmake_minimum_required(VERSION 3.21)
get_filename_component(root ${CMAKE_CURRENT_LIST_DIR} DIRECTORY)
set(dist ${root}/dist)

function(run)
  execute_process(COMMAND ${ARGV} WORKING_DIRECTORY ${root} RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "Fehlgeschlagen: ${ARGV}")
  endif()
endfunction()

# Erst alles bauen, damit bei einem Fehler der alte Stand liegen bleibt.
foreach(preset windows windows-md)
  run(${CMAKE_COMMAND} --preset ${preset})
  run(${CMAKE_COMMAND} --build --preset ${preset} --parallel)
endforeach()
find_program(python NAMES python python3 REQUIRED)
run(${python} docs/markdown.py)

file(REMOVE_RECURSE ${dist})
# Getrennte Verzeichnisse: Die CMake-Pakete der beiden Laufzeit-Varianten haben gleiche Dateinamen.
run(${CMAKE_COMMAND} --install build --config Release --prefix ${dist}/windows)
run(${CMAKE_COMMAND} --install build-md --config Release --prefix ${dist}/windows-md)
foreach(tool gtw_cpp gtw_list gtw_feature gtw_grab gtw_events gtw_file)
  file(COPY ${root}/build/Release/${tool}.exe DESTINATION ${dist}/bin)
endforeach()
# Aus dem Preset windows, dort braucht die DLL keine VC-Laufzeit. Einzeln, damit keine Reste von pip mitkommen.
set(package ${root}/build/python/Release)
file(COPY ${package}/gtw/__init__.py ${package}/gtw/gtw.dll DESTINATION ${dist}/python/gtw)
file(COPY ${package}/licenses ${package}/pyproject.toml ${package}/setup.py DESTINATION ${dist}/python)
file(COPY ${root}/build/doxygen/markdown/ DESTINATION ${dist}/doc)
