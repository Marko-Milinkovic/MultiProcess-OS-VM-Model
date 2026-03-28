#pragma once

#include "types.hpp"

#include <array>
#include <cstddef>
#include <optional>

namespace vm {

// Whole RAM is organized into 16 frames, each 256 bytes long, so total capacity is 4096 bytes
/// Per-frame metadata (spec: free, owning pid/vpn, dirty, referenced).
struct FrameInfo {
    bool free{true}; // if true: this frame is not holding any resident page, safe to give to a faulting page
                     // used when finding a free frame and running to pick a victim frame
    std::optional<PID> pid{}; // which process is using this frame ( if any )
                              // during eviction, this process' PTE and TLB entry need to be updated
    std::optional<VPN> vpn{}; // which virtual page of PID process is mapped into this frame ( if any )
    bool dirty{false}; // on eviction, if dirty, must write to swap before eviction
    bool referenced{false}; // this frame's page has been used recently enough that Clock policy cares
};

/// 4096 bytes of RAM (16 frames × 256 bytes). Page contents live here; page tables do not.
class PhysicalMemory {
public:
    PhysicalMemory();

    // reminder: PA is 12 bits [4 bits PFN | 8 bits OFFSET], so it can address 4096 bytes of physical memory [0-15] * [0-255]
    Byte read_byte(PA pa) const; // read a byte from the physical memory at the given physical address
    void write_byte(PA pa, Byte value); // stores value at the given physical address in storage_

    /// Physical address of the first byte of `pfn` (offset 0 within the frame).
    // Used when you need a base address for a frame to copy data into/out of it
    PA frame_base_pa(PFN pfn) const;

    /// Copy exactly `PAGE_SIZE` bytes from `src` into `pfn`.
    // copies exactly PAGE_SIZE (256) bytes from src (virtual page) into the given frame (physical memory)
    void copy_page_into_frame(PFN pfn, Byte const* src);

    /// Copy exactly `PAGE_SIZE` bytes from `pfn` to `dst`.
    // copies exactly PAGE_SIZE (256) bytes from the given frame pfn in storage_ to dst 
    // use: evict a dirty page to swap (write victim's bytes out)
    void copy_page_out_of_frame(PFN pfn, Byte* dst) const;

    FrameInfo& frame_info(PFN pfn); // get the FrameInfo for the given frame number
    FrameInfo const& frame_info(PFN pfn) const; // get the FrameInfo for the given frame number ( read-only version )

private:
    static std::size_t pa_to_linear_offset(PA pa);

    std::array<Byte, constants::PHYSICAL_MEMORY_BYTES> storage_{}; // 16 frames * 256 bytes = 4096 bytes of physical memory
    std::array<FrameInfo, constants::FRAME_COUNT> frames_{}; // this is per-frame bookkeeping, one struct per frame
    // it does not hold page data, only who is using the frame and how it's being treated for replacement and eviction
    // So: 
    // - PageTable = OS view per virtual page 
    // - FrameInfo = OS view per physical frame
    // The Pager keeps PTE and FrameInfo in sync when it maps/evicts same mapping
};

}  // namespace vm
