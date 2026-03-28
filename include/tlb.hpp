#pragma once

#include "types.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace vm {

// one entry in the TLB, one for each (pid, vpn) pair! 
struct TLBEntry {
    bool valid{false}; // in real machine updated under OS rules 
                       // in my project, OS is simulated by MMU + Pager + SwapManager + ClockReplacer
                       // so this flag is updated when: 
                       // 1. after a successful fault resolution ( valid = true ) [called by MMU]
                       // ( page loaded into RAM from swap, PTE updated , TLB updated )
                       // 2. when a page is evicted from RAM ( valid = false ) [called by Pager]

    PID pid{}; // entries are [PID + VPN]-tagged, so each entry is unique for a given (pid, vpn) pair
               // Process A's line for VPN 5 and Process B's line for VPN 5 are different entries
    VPN vpn{};
    PFN pfn{};
    std::uint64_t last_used{0};
};

/*

LRU implementation:

- TLB keeps global counter next_stamp which is incremented on each lookup or insert

- lookup gets a hit -> that entry's last_used = to ++next_stamp_
- insert adds or updates an entry -> same as lookup, last_used = ++next_stamp_

- victim choice: the entry with the smallest last_used is the victim
- when a page is evicted from RAM, its TLB entry is invalidated ( valid = false )

*/

/// 8-entry fully associative TLB; tags are (pid, vpn). LRU via `last_used` stamp.
class TLB {
public:
    /// Counts one lookup. On hit, refreshes LRU stamp and returns PFN.
    // called by MMY on every memory acces that needs translation ( every READ or WRITE ), as first step
    // hit ? -> true [done with translation] ; false [continue to page table and maybe pager]
    std::optional<PFN> lookup(PID pid, VPN vpn);

    /// After a successful page-table translation, install or refresh (pid, vpn) -> pfn.
    // called by MMY when TLB miss + PTE present or TLB miss + page fault resolved
    void insert(PID pid, VPN vpn, PFN pfn);
    // if all 8 entries are valid, pick the one with the smallest last_used and overwrite it 
    // important: this is not same as invalidate! ( page can still be present in RAM but removed from TLB )
    // during insert, invalidate is not called, because valid = true after removing victim and inserting new page

    /// Drop entry for (pid, vpn) when its page leaves RAM (eviction).
    // means this translation is no longer valid/mapping must be dropped 
    // typically called by Pager when a page is evicted from RAM to swap
    void invalidate(PID pid, VPN vpn);

    // used for statistics logging
    std::uint64_t total_lookups() const { return lookups_; }
    std::uint64_t hits() const { return hits_; }
    std::uint64_t misses() const { return misses_; }
    double hit_rate() const;

private:
    std::uint64_t next_stamp_{0};
    std::array<TLBEntry, constants::TLB_ENTRY_COUNT> entries_{};

    std::uint64_t lookups_{0};
    std::uint64_t hits_{0};
    std::uint64_t misses_{0};
};

}  // namespace vm
