add_subdirectory(third_party)

file(GLOB_RECURSE RENDER_SOURCES CONFIGURE_DEPENDS "source/*.cpp")
file(GLOB_RECURSE RENDER_HEADERS CONFIGURE_DEPENDS "include/*.hpp" "include/*.h")

add_library(Render STATIC ${RENDER_SOURCES} ${RENDER_HEADERS})

target_include_directories(Render
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include>
        PRIVATE
            $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Engine/include>
)

target_link_libraries(Render
        PUBLIC
            Core
            SFML::Graphics
            SFML::Window
            SFML::System
            SFML::Audio
            SFML::Network
        PRIVATE
            pl_mpeg
)