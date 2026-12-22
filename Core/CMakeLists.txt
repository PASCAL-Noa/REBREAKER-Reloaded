file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS "source/*.cpp")
file(GLOB_RECURSE CORE_HEADERS CONFIGURE_DEPENDS "include/*.hpp" "include/*.h" "include/*.inl")

add_library(Core STATIC ${CORE_SOURCES} ${CORE_HEADERS})

target_include_directories(Core PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(Core PUBLIC
        SFML::Graphics
        SFML::Audio
        SFML::System
)
