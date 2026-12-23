include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS "source/*.cpp")
file(GLOB_RECURSE ENGINE_HEADERS CONFIGURE_DEPENDS "include/*.hpp" "include/*.h")

add_library(Engine STATIC ${ENGINE_SOURCES} ${ENGINE_HEADERS})
add_library(RebreakerEngine::Engine ALIAS Engine)

target_compile_features(Engine PUBLIC cxx_std_20)

target_include_directories(Engine PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(Engine PUBLIC Core Render Audio)

# ==============================================================================
# Standalone RebreakerEngine SDK Install & CMake Package Export
# ==============================================================================
set(REBREAKER_ENGINE_VERSION "1.0.0")
set(REBREAKER_ENGINE_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/RebreakerEngine")

install(TARGETS Engine Core Render Audio pl_mpeg
        EXPORT RebreakerEngineTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

install(DIRECTORY "${CMAKE_SOURCE_DIR}/Core/include/"   DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/Render/include/" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/Audio/include/"  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/Engine/include/" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

install(EXPORT RebreakerEngineTargets
        FILE RebreakerEngineTargets.cmake
        NAMESPACE RebreakerEngine::
        DESTINATION "${REBREAKER_ENGINE_INSTALL_CMAKEDIR}"
)

configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/RebreakerEngineConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/RebreakerEngineConfig.cmake"
        INSTALL_DESTINATION "${REBREAKER_ENGINE_INSTALL_CMAKEDIR}"
)

write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/RebreakerEngineConfigVersion.cmake"
        VERSION "${REBREAKER_ENGINE_VERSION}"
        COMPATIBILITY SameMajorVersion
)

install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/RebreakerEngineConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/RebreakerEngineConfigVersion.cmake"
        DESTINATION "${REBREAKER_ENGINE_INSTALL_CMAKEDIR}"
)

# Optional Doxygen API documentation target (`cmake --build <dir> --target RebreakerEngineDocs`)
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/Doxyfile")
    add_custom_target(RebreakerEngineDocs
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_SOURCE_DIR}/build/docs"
            COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/Doxyfile"
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            COMMENT "Generating RebreakerEngine Doxygen HTML documentation..."
            VERBATIM
    )
endif()