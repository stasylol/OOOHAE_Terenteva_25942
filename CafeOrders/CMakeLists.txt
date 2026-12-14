cmake_minimum_required(VERSION 3.16)
project(CafeOrders LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

add_library(cafe_core
    src/model.cpp
    src/storage.cpp
    src/discount.cpp
)
target_include_directories(cafe_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(cafe_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(cafe_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Консольная версия (старая, для демонстрации ООП/логики без Qt)
add_executable(CafeOrders src/main.cpp)
target_link_libraries(CafeOrders PRIVATE cafe_core)

# GUI-версия на Qt6
find_package(Qt6 COMPONENTS Widgets PrintSupport QUIET)
if(Qt6_FOUND)
    add_executable(CafeOrdersGUI
        src/gui_main.cpp
        src/mainwindow.cpp
    )
    target_link_libraries(CafeOrdersGUI PRIVATE cafe_core Qt6::Widgets Qt6::PrintSupport)

    # Копируем assets рядом с бинарником после сборки
    add_custom_command(TARGET CafeOrdersGUI POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:CafeOrdersGUI>/assets
    )
    if(APPLE)
        set_target_properties(CafeOrdersGUI PROPERTIES
            MACOSX_BUNDLE FALSE
        )
    endif()
    message(STATUS "Qt6 найден: будет собрана GUI-версия CafeOrdersGUI")
else()
    message(STATUS "Qt6 не найден: GUI-версия CafeOrdersGUI пропущена (консольная версия собирается)")
endif()
