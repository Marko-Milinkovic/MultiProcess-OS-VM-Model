#pragma once

#include "types.hpp"

#include <array>
#include <cstddef>
#include <optional>

namespace vm {

/// One PTE per VPN. See specs.txt for state combinations (allocated / present / swap).
// descriptor for a single virtual page
struct PageTableEntry {
    bool allocated{false}; // the page is part of the process's legal address space but not loaded into physical memory yet
    // many allocated pages are not in physical memory yet - demand paging (pages are loaded on first access)
    
    bool present{false};  // true if the page is currently in physical memory, meaning there is valid PFN in frame_number
    
    std::optional<PFN> frame_number{}; // PFN of the frame that the page is currently mapped into
    
    bool dirty{false}; // true if the page has been modified/written since it was last written to disk
    // the page's copy in RAM is newer than what's on swap
    // if dirty is true - must write to disk before eviction
    
    bool referenced{false}; // the page has been used, meaning read and/or write recently enough that Clock policy cares
    
    bool in_swap{false}; // for this virtual page, we have a swap-backed copy ( on disk ) of its bytes
    // typical usage: page is evicted from RAM, but its bytes are copied out to swap and can be brought back later
    // so this project's specs idea is: 
    // present == false and in_swap == false means:
    //    - allocated but never filled, or never written to swap -> first acces can zero-fill
    // present == false and in_swap == true means:
    //    - page is not in RAM, but has a swap-backed copy (on disk), next fault reads swapm not zeros

    std::optional<int> swap_slot{}; // stores which slot index holds this page's content when it is not in RAM
};
// swap (disk) is used to store pages that are not yet loaded into physical memory
// in this project, it is implemented as a vector of byte arrays, each 256 bytes long
// it exists, so that when RAM is full, pages can leave RAM but their bytes are not thrown away, but copied out to swap and can be brought back later
// RAM has frame numbers [0-15], Swap has slots [] ( grow as needed policy )

/// Linear page table: 256 entries (one per VPN).
// Size of PageTable: 256 entries ( one for each virtual page ) * sizeof(PageTableEntry)
// In this project, PageTables will not be stored in simulated 4096B RAM ! ( they are separate from RAM )
// GENERAL PURPOSE: to store metadata for each virtual page
// - per process translation table for virtual to physical address translation
// - records what OS knows about each page of that process's virtual address space

class PageTable {
public:

    PageTableEntry& at(VPN vpn); // get the PageTableEntry for the given VPN, used by ALLOC, MMU and Pager
    PageTableEntry const& at(VPN vpn) const; // get the PageTableEntry for the given VPN ( read-only version )

    
    // used to resever virtual pages. It sets page's flags (allocated = true, present = false, in_swap = false)
    void mark_allocated(VPN vpn); // so it tells: this VPN is part of the process's legal range, nothing loaded into RAM yet, no frame, no swap slot, dirty/referenced false
    // it means page may be accessed later, demand paging will load it on first real access 


    /// ALLOC: page is part of the address space but not loaded (demand paging).
    // this method will be called by Process ( during ALLOC ) 
    // Process will reserve a region of virtual pages, and mark them as allocated
    /// Mark every VPN from `first_inclusive` through `last_inclusive` (inclusive). Requires `first_inclusive <= last_inclusive`.
    void mark_range_allocated(VPN first_inclusive, VPN last_inclusive); 
    // calls mark_allocated for each VPN in the range 


    // These methods will be used by MMU and Pager to update the page table entry
    /// Reset a PTE to the fully unallocated state.
    void clear_entry(VPN vpn); // unvalidates the page table entry, sets all flags to false

    void set_referenced(VPN vpn, bool value);   // sets the referenced bit to the given value
    void set_dirty(VPN vpn, bool value);        // sets the dirty bit to the given value    

private:
    // a fixed sized array of PageTableEntry, one for each virtual page
    // size is VIRTUAL_PAGES_PER_PROCESS, which is 256 ( one for each virtual page )
    std::array<PageTableEntry, constants::VIRTUAL_PAGES_PER_PROCESS> entries_{};
};

}  // namespace vm
