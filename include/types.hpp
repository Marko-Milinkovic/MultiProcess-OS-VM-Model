#pragma once

#include <cstddef>
#include <cstdint>

namespace vm {

/*
 * Version 1 address / memory model (see specs.txt):
 *
 * Processes: 8 (PIDs 0 .. 7).
 *
 * Virtual address (16 bits):  VA = [ VPN (8) | OFFSET (8) ]
 *   - 256 virtual pages per process, 64 KiB per process.
 *
 * Physical address (12 bits): PA = [ PFN (4) | OFFSET (8) ]
 *   - 16 frames, 256 bytes per frame, 4096 bytes RAM total.
 *
 * TLB: 8 entries, fully associative; tags are (pid, vpn).
 */

namespace constants {

/*

constexpr meaning the value must be computable at compile time

inline meaning multiple definitions of the same variable are allowed across translation units
without it linker would complain about multiple definitions
if a header file contains something like: const std::size_t PAGE_SIZE = 256;
then every file that includes that header file will have a different definition of PAGE_SIZE
and the linker would complain about multiple definitions
every .cpp file that includes that header gets its own global variable definition named PAGE_SIZE 
in its object file. The linker then sees several different definitions of the same symbol 
and reports multiple definition errors 

*/

inline constexpr std::size_t PROCESS_COUNT = 8;  

inline constexpr std::size_t PAGE_SIZE = 256; // 256 bytes per page
inline constexpr std::size_t FRAME_COUNT = 16; // 16 frames in physical memory
inline constexpr std::size_t TLB_ENTRY_COUNT = 8;

inline constexpr std::size_t VA_BITS = 16; // 16 bits for virtual address
inline constexpr std::size_t PA_BITS = 12; // 12 bits for physical address

inline constexpr std::size_t OFFSET_BITS = 8; // 8 bits for offset
inline constexpr std::size_t VPN_BITS = 8; // 8 bits for virtual page number ( 2^8 = 256 virtual pages per process )
inline constexpr std::size_t PFN_BITS = 4; // 4 bits for physical page number (2^4 = 16 frames)

inline constexpr std::size_t VIRTUAL_PAGES_PER_PROCESS = 256; // 256 virtual pages per process
inline constexpr std::size_t PHYSICAL_MEMORY_BYTES = FRAME_COUNT * PAGE_SIZE; // 4096 bytes of physical memory

// Masks for low bits after shifting (or for offset within page/frame).
inline constexpr std::uint16_t OFFSET_MASK = 0xFFu; // Keep only the last 8 word bits
inline constexpr std::uint16_t VPN_MASK = 0xFFu; // Keep only VPN bits after va >> 8
inline constexpr std::uint16_t PFN_MASK = 0x0Fu; // Keep only PFN bits after pa >> 8
// we perform shifting operations because VPN and PFN are soted as integers, and will be used for indexing/addressing 
// (so we need them as real numbers, not as bits)

}  // namespace constants


// static_assert tells the compiler to check if the constant expression (condition) is true
// if the condition is false, the compiler will report an error
// this is useful to check if the constants are correct
// if the constants are not correct, the program will not compile
// so if someone later changes PAGE_SIZE for example, and they no longer match the condition, the program will not compile
// chekcs are not fixed to let's say PAGE_SIZE == 256, because overall relathionship between numbers must be correct:
// for example, PAGE_SIZE = 2^OFFSET_BITS and that should always be true
static_assert(constants::PAGE_SIZE == (std::size_t{1} << constants::OFFSET_BITS)); 
static_assert(constants::VIRTUAL_PAGES_PER_PROCESS == (std::size_t{1} << constants::VPN_BITS));
static_assert(constants::FRAME_COUNT == (std::size_t{1} << constants::PFN_BITS));
static_assert(constants::VA_BITS == constants::VPN_BITS + constants::OFFSET_BITS);
static_assert(constants::PA_BITS == constants::PFN_BITS + constants::OFFSET_BITS);
static_assert(constants::PHYSICAL_MEMORY_BYTES == 4096);

using PID = std::uint8_t; // 8 bits for process ID (0-7), we will have 8 processes 
using VPN = std::uint8_t; // each process has 256 virtual pages, so we need 8 bits for the VPN
using PFN = std::uint8_t; // each frame has 256 bytes, so we need 8 bits for the PFN, pages and frames are the same size
using VA = std::uint16_t; // 16 bits for virtual address, 8 bits for the VPN and 8 bits for the offset
using PA = std::uint16_t; // 12 bits for physical address, 4 bits for the PFN and 8 bits for the offset
using Byte = std::uint8_t; 



enum class AccessType : std::uint8_t {
    Read,
    Write,
};

enum class OperationType : std::uint8_t {
    Alloc,
    Read,
    Write,
};

}  // namespace vm
