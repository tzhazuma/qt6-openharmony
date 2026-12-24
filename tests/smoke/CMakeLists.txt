cmake_minimum_required(VERSION 3.16)
project(qt683_ohos_smoke LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8.3 REQUIRED COMPONENTS Core Gui)

add_executable(smoke main.cpp)
target_link_libraries(smoke PRIVATE Qt6::Core Qt6::Gui)
