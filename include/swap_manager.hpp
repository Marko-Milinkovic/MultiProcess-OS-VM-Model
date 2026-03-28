#pragma once

#include "types.hpp"

#include <array>
#include <cstdint>
#include <vector>


namespace vm {

/// Simulated disk: page-sized slots, grow on demand. Spec: disk read = load from swap; disk write = evicted dirty page written out.
class SwapManager {
public:
    /// Append a new slot (zero-filled page buffer). Returns its index.
    // called by Pager must back a page on disk for the first time 
    // ( typically: victim is dirty and the PTE's swap_slot is not set yet )
    // then, store that returned index in the PTE's swap_slot, and call write_page to copy the page's bytes into the new slot
    int allocate_slot();

    /// Overwrite slot `slot_index` with `PAGE_SIZE` bytes from `src`. Counts as one disk write.
    // if the victim is dirty, copy out of RAM into the given slot
    // if the PTE already contains swap_slot, directly call this method ( no need for allocate_slot first )
    void write_page(int slot_index, Byte const* src);

    /// Copy `PAGE_SIZE` bytes from slot `slot_index` into `dst`. Counts as one disk read.
    // used on a PAGE FAULT: PTE says in_swap is true and swap_slot is set ( read page from swap into RAM, then update PTE and TLB )
    void read_page(int slot_index, Byte* dst);

    std::size_t slot_count() const { return slots_.size(); } // returns the total number of swap slots

    // used for statistics logging
    std::uint64_t disk_reads() const { return disk_reads_; } 
    std::uint64_t disk_writes() const { return disk_writes_; }

private:
    std::vector<std::array<Byte, constants::PAGE_SIZE>> slots_;
    std::uint64_t disk_reads_{0};
    std::uint64_t disk_writes_{0};
};

}  // namespace vm
