cmake_minimum_required(VERSION 3.16)
project(lab2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Werror)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
find_package(Threads REQUIRED)

# Все *.cpp подхватываются автоматически.
file(GLOB COMMON_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
file(GLOB CONN_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/conn_*.cpp)
list(REMOVE_ITEM COMMON_SOURCES ${CONN_SOURCES} ${CMAKE_SOURCE_DIR}/src/host.cpp)

add_library(common OBJECT ${COMMON_SOURCES})
target_include_directories(common PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(common PUBLIC Qt${QT_VERSION_MAJOR}::Widgets Threads::Threads rt)

enable_testing()

add_executable(test_game test/test_game.cpp src/game.cpp)
target_include_directories(test_game PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME game COMMAND test_game)

# Для каждого conn_<код>.cpp: host_<код> в корне проекта и тест связи.
foreach(conn_source ${CONN_SOURCES})
    get_filename_component(name ${conn_source} NAME_WE)
    string(REPLACE "conn_" "" code ${name})

    add_library(${name} OBJECT ${conn_source})
    target_link_libraries(${name} PUBLIC common)

    add_executable(host_${code} src/host.cpp)
    target_link_libraries(host_${code} PRIVATE ${name} common)
    set_target_properties(host_${code} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR})

    add_executable(test_${name} test/test_conn.cpp)
    target_link_libraries(test_${name} PRIVATE ${name} common)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endforeach()
