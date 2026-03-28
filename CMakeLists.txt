cmake_minimum_required(VERSION 3.16)
project(virtual_memory_sim LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(vm_sim
    src/main.cpp
    src/address.cpp
    src/process.cpp
    src/page_table.cpp
    src/tlb.cpp
    src/physical_memory.cpp
    src/swap_manager.cpp
    src/clock_replacer.cpp
    src/pager.cpp
    src/mmu.cpp
    src/simulator.cpp
    src/stats.cpp
)

target_include_directories(vm_sim PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
