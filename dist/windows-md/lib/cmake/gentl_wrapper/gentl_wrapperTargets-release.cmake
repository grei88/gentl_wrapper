#----------------------------------------------------------------
# Generated CMake target import file for configuration "Release".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "gentl_wrapper::gentl_wrapper" for configuration "Release"
set_property(TARGET gentl_wrapper::gentl_wrapper APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(gentl_wrapper::gentl_wrapper PROPERTIES
  IMPORTED_LINK_INTERFACE_LANGUAGES_RELEASE "C;CXX"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/gentl_wrapper_md.lib"
  )

list(APPEND _cmake_import_check_targets gentl_wrapper::gentl_wrapper )
list(APPEND _cmake_import_check_files_for_gentl_wrapper::gentl_wrapper "${_IMPORT_PREFIX}/lib/gentl_wrapper_md.lib" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
