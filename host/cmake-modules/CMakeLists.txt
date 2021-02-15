cmake_minimum_required(VERSION 3.15)

project(cmake-modules
    VERSION 0.7.0
    DESCRIPTION "A collection of cmake modules for Esperanto projects"
    LANGUAGES NONE)

# List of CMake modules to install
set(CMAKE_MODULES
    CommonProjectSettings.cmake
    CompilerCache.cmake
    CompilerOptions.cmake
    CompilerSanitizers.cmake
    CompilerWarnings.cmake
    DeviceUtils.cmake
    StaticAnalyzers.cmake
)

# Install all CMake modules to the cmake subdirectory
install(FILES ${CMAKE_MODULES}
    DESTINATION cmake
    COMPONENT cmake-modules)

# Create and install cmake-modules-config.cmake
set(CMAKE_MODULES_CONFIG_CONTENT "
# cmake-modules-config.cmake
# Configuration file for cmake-modules package

set(CMAKE_MODULES_VERSION ${PROJECT_VERSION})

# Add this package's cmake directory to CMAKE_MODULE_PATH
get_filename_component(CMAKE_MODULES_CMAKE_DIR \"\${CMAKE_CURRENT_LIST_DIR}\" ABSOLUTE)
list(APPEND CMAKE_MODULE_PATH \"\${CMAKE_MODULES_CMAKE_DIR}\")

# Mark package as found
set(cmake-modules_FOUND TRUE)

# List of available modules (for informational purposes)
set(CMAKE_MODULES_AVAILABLE
    CommonProjectSettings
    CompilerCache
    CompilerOptions
    CompilerSanitizers
    CompilerWarnings
    DeviceUtils
    StaticAnalyzers
)
")

# Write the config file to build directory and install it
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cmake-modules-config.cmake" 
     "${CMAKE_MODULES_CONFIG_CONTENT}")

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/cmake-modules-config.cmake"
    DESTINATION cmake
    COMPONENT cmake-modules)

# Create and install version file
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/cmake-modules-config-version.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/cmake-modules-config-version.cmake"
    DESTINATION cmake
    COMPONENT cmake-modules)

# Display summary
message(STATUS "cmake-modules package configuration:")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  Modules: ${CMAKE_MODULES}")
message(STATUS "  Install destination: \${CMAKE_INSTALL_PREFIX}/cmake")