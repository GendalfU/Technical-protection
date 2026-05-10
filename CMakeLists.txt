cmake_minimum_required(VERSION 3.10)

project(LFSR_Image_Scrambler)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenCV REQUIRED)

add_executable(lfsr_scrambler main.cpp)

target_link_libraries(lfsr_scrambler ${OpenCV_LIBS})
