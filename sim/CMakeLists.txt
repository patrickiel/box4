cmake_minimum_required(VERSION 3.16)
project(dl4sim CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

# dsp56300 (GPLv3), checked out next to this project
set(DSP56300_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/dsp56300 CACHE PATH "dsp56300 checkout")
add_subdirectory(${DSP56300_DIR} dsp56300 EXCLUDE_FROM_ALL)

add_library(dl4core STATIC dl4rom.cpp dl4rom.h dl4sim.cpp dl4sim.h sha256.h mcs51.cpp mcs51.h machine.cpp machine.h)
target_include_directories(dl4core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${DSP56300_DIR}/source)
target_link_libraries(dl4core PUBLIC dsp56kEmu)

add_executable(dl4sim main.cpp wav.h)
target_link_libraries(dl4sim PRIVATE dl4core)

# the whole pedal: original 8051 firmware + DSP program (DL4, MM4, FM4)
add_executable(pedalsim pedal.cpp wav.h)
target_link_libraries(pedalsim PRIVATE dl4core)
