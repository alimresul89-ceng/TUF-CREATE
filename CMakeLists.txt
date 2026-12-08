cmake_minimum_required(VERSION 3.16)
project(tuf_crate VERSION 7.8 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets DBus)

# 1. Ana C++ Qt6 Uygulaması (Widgets + D-Bus 0ms olay dinleme)
add_executable(tuf-crate main.cpp)
target_link_libraries(tuf-crate PRIVATE Qt6::Widgets Qt6::DBus)

# 2. Ultra-Hızlı Salt Okunur EC RPM + Intel RAPL Watt Yardımcısı (<1 ms)
add_executable(tuf-ec-rpm tuf_ec_rpm.cpp)
