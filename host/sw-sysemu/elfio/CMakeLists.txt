cmake_minimum_required(VERSION 3.21)
project(elfio VERSION 3.12.0 LANGUAGES CXX)

# Create the header-only library target
add_library(elfio INTERFACE)
add_library(elfio::elfio ALIAS elfio)

# Set the include directories
target_include_directories(elfio INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# Require C++11 or later
target_compile_features(elfio INTERFACE cxx_std_11)

# Include GNUInstallDirs for standard installation directories
include(GNUInstallDirs)

# Install the headers
install(FILES
    elfio.hpp
    elfio_array.hpp
    elfio_dump.hpp
    elfio_dynamic.hpp
    elfio_header.hpp
    elfio_modinfo.hpp
    elfio_note.hpp
    elfio_relocation.hpp
    elfio_section.hpp
    elfio_segment.hpp
    elfio_strings.hpp
    elfio_symbols.hpp
    elfio_utils.hpp
    elfio_version.hpp
    elf_types.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/elfio
)

# Install the COPYING file as well
install(FILES COPYING
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
)

# Install the target
install(TARGETS elfio
    EXPORT elfioTargets
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# Install the export set
install(EXPORT elfioTargets
    FILE elfioTargets.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/elfio
)

# Create and install the package configuration files
include(CMakePackageConfigHelpers)

# Generate the config file
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/elfioConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/elfioConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/elfio
)

# Generate the version file
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/elfioConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

# Install the configuration files
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/elfioConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/elfioConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/elfio
)