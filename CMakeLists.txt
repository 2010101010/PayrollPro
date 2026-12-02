cmake_minimum_required(VERSION 3.21)
project(PayrollPro VERSION 0.7.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets Sql Network Svg)
find_package(Qt6 OPTIONAL_COMPONENTS Test)

# Target resmi: Qt 6.10 + MinGW 64-bit (GCC). Tidak ada konfigurasi khusus MSVC.
add_compile_options(-Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8)

# Seluruh kode kecuali main.cpp masuk ke library agar bisa diuji.
file(GLOB_RECURSE PP_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(FILTER PP_SOURCES EXCLUDE REGEX ".*/src/app/main\\.cpp$")

# Kode UI memakai QSS besar dan banyak widget: tautkan Qt dengan AUTORCC bila ada resource.
add_library(payrollpro_core STATIC ${PP_SOURCES})
target_include_directories(payrollpro_core PUBLIC src)
target_link_libraries(payrollpro_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql Qt6::Network Qt6::Svg)

qt_add_executable(PayrollPro WIN32 src/app/main.cpp)
target_link_libraries(PayrollPro PRIVATE payrollpro_core)

# Salin config/ (berisi payrollpro.ini.example) ke samping .exe
add_custom_command(TARGET PayrollPro POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/config $<TARGET_FILE_DIR:PayrollPro>/config
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/resources $<TARGET_FILE_DIR:PayrollPro>/resources)

if(Qt6Test_FOUND)
    enable_testing()
    qt_add_executable(tst_passwordhasher tests/tst_passwordhasher.cpp)
    target_link_libraries(tst_passwordhasher PRIVATE payrollpro_core Qt6::Test)
    add_test(NAME passwordhasher COMMAND tst_passwordhasher)
endif()
