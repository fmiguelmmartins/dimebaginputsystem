cmake_minimum_required(VERSION 3.28)

project(DimebagInputSystem LANGUAGES CXX)

include(FetchContent)

option(DIMEBAG_FETCH_SFML3 "Fetch SFML 3" ON)
option(DIMEBAG_FETCH_SDL3  "Fetch SDL 3" ON)

option(DIMEBAG_BUILD_EXAMPLES "Build DimebagInputSystem examples" ON)

add_library(DimebagInputSystem INTERFACE)

target_include_directories(DimebagInputSystem
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(DimebagInputSystem
        INTERFACE
        cxx_std_23
)

# ------------------------------------------------------------
# SFML 3
# ------------------------------------------------------------

if (DIMEBAG_FETCH_SFML3)

    FetchContent_Declare(
            SFML
            GIT_REPOSITORY https://github.com/SFML/SFML.git
            GIT_TAG 3.0.2
    )

    FetchContent_MakeAvailable(SFML)

    target_link_libraries(DimebagInputSystem
            INTERFACE
            SFML::Graphics
            SFML::Window
            SFML::System
    )

    target_compile_definitions(DimebagInputSystem
            INTERFACE
            DIMEBAG_INPUT_HAS_SFML3
    )

endif()

# ------------------------------------------------------------
# SDL 3
# ------------------------------------------------------------

if (DIMEBAG_FETCH_SDL3)

    FetchContent_Declare(
            SDL3
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG release-3.2.0
    )

    FetchContent_MakeAvailable(SDL3)

    target_link_libraries(DimebagInputSystem
            INTERFACE
            SDL3::SDL3
    )

    target_compile_definitions(DimebagInputSystem
            INTERFACE
            DIMEBAG_INPUT_HAS_SDL3
    )

endif()

# ------------------------------------------------------------
# Examples
# ------------------------------------------------------------

if (DIMEBAG_BUILD_EXAMPLES)

    if (DIMEBAG_FETCH_SFML3)

        add_executable(DimebagInputSystem_SFML3_Example
                examples/sfml3_example.cpp
        )

        target_link_libraries(DimebagInputSystem_SFML3_Example
                PRIVATE
                DimebagInputSystem
        )

    endif()

    if (DIMEBAG_FETCH_SDL3)

        add_executable(DimebagInputSystem_SDL3_Example
                examples/sdl3_example.cpp
                include/MathVector.cpp
        )

        target_link_libraries(DimebagInputSystem_SDL3_Example
                PRIVATE
                DimebagInputSystem
        )

        add_custom_command(TARGET DimebagInputSystem_SDL3_Example POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        $<TARGET_RUNTIME_DLLS:DimebagInputSystem_SDL3_Example>
                        $<TARGET_FILE_DIR:DimebagInputSystem_SDL3_Example>
                COMMAND_EXPAND_LISTS
        )

    endif()

endif()