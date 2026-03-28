#pragma once

#include "page_table.hpp"
#include "types.hpp"

#include <array>
#include <cstdint>
#include <optional>

/*

PAGER: Responibilites, Purpose, and where it fits in the whole Project

Operating-system memory manager slice of my whole simulation 

Single memory access is a pipeline consisting of following steps:
   1. Simulator runs the next RD/WR for some PID at a VA 
   2. MMU splits VA -> VPN + OFFSET, checks bounds, then tries to get a PFN
   3. First it checks TLB, if hit: return PFN + OFFSET as PA
   4. If TLB miss: consult page table
   5. If the PTE says the page is not present in RAM, but the accesss is legal ( allocated ) -> PAGE FAULT
   6. From here, OS takes over, in this project, that is Pager
   7. Pager brings the page into a frame, fixes PTEs, frame metadatam swap, and TLB invalidation when something is ecivted 
   8. When the Pager returns, the MMU has a valid PFN, can insert/update the TLB, form PA, and read/write PhysicalMemory

Pager purpose: Make a non-resident but valid virtual page resident in RAM by picking a frame ( free or Clock victim )

*/

namespace vm {

/*

Dependencies:

PhysicalMemory: Pager needs to find free frame or Clock victim frame, copy bytes in/out and read/write FrameInfo
SwapManager: When a victim is dirty or the faulting page comes from swap, the Pager must wr/rd full pages on the simulated disk 
ClockReplacer: When no frame is free in RAM, the Pager must pick a victim PFN using the Clock policy
TLB: After eviction, the old (pid,vpn) -> pfn mapping is no longer valid, the Pager invalidates that entry so the MMU won't use a stale translation
Process: Page tables are per process. The Pager must update the faulting process's PTE and, on eviction, the victim process's PTE

*/

class PhysicalMemory;
class SwapManager;
class ClockReplacer;
class TLB;
class Process;

/// Page fault handler: free frame or Clock eviction, swap I/O, PTE + frame metadata + TLB invalidation.
class Pager {
public:
    Pager(PhysicalMemory& memory, SwapManager& swap, ClockReplacer& clock, TLB& tlb);

    // called once at init by Simulator to set the process pointer for each PID
    void set_process(PID pid, Process* process);

    /// `pte` for `vpn` must be allocated and not present. Returns PFN holding the page after resolution.
    /*
    
    Called exclusively by MMU when TLB miss + PTE check unsuccessful ( PTE says page is not present in RAM )
    
    handle_page_fault(pid, vpn)
    │
    ├─ Q1: Where do the FAULTING page's bytes come from?
    │   │
    │   ├─ A) NOT on swap (first touch / only ever demand-zero) [DEMAND PAGING]*
    │   │      → Load: 256 bytes of zeros into the chosen frame 
    │   │      → After install: PTE says resident; no swap slot for this page
    │   │
    │   └─ B) ON swap (was evicted before; swap_slot knows where on "disk") [PTE lookup for swap_slot][disk is populated by evicting a dirty page]
    │          → Load: read that slot into the chosen frame
    │          → After install: PTE says resident; still "has a copy on swap"
    │                (swap_slot kept — useful next eviction)
    │
    ├─ Q2: How do we get a FRAME for this page?
    │   │
    │   ├─ 1) FREE frame exists
    │   │      → Use it. No other process loses a mapping.
    │   │      → No TLB invalidate here (nothing evicted)
    │   │
    │   └─ 2) NO free frame — RAM full
    │          → Clock picks one VICTIM frame (some other pid/vpn resident there)
    │          │
    │          ├─ Q3: Victim dirty?
    │          │   │
    │          │   ├─ YES (clean in RAM ≠ matches disk)
    │          │   │      → Write victim's 256 bytes to swap (new or reused slot)
    │          │   │      → Victim PTE: not present, points to swap, not dirty
    │          │   │      → TLB: invalidate (victim_pid, victim_vpn)
    │          │   │
    │          │   └─ NO
    │          │          → No disk write for victim
    │          │          → Victim PTE: not present, clear frame link
    │          │          → If victim had no swap copy: drop slot; if it did: keep swap info
    │          │          → TLB: invalidate (victim_pid, victim_vpn)
    │          │
    │          → Reuse that physical frame for the FAULTING page
    │
    └─ Finally (all paths converge)
        → Install faulting mapping: PTE present + frame# + referenced;
            FrameInfo says who owns this frame (pid, vpn)
        → Return PFN to MMU → MMU fills TLB and completes read/write
    
    *DEMAND PAGING*:
        ALLOC sets allocated = true, present = false - the page is valid virtually, but not in RAM yet
        first READ/WRITE to that page -> MMU sees allocated = true, present = false -> PAGE FAULT
        SO page is not resident until first access, then brought into a frame by Pager


    */
    PFN handle_page_fault(PID pid, VPN vpn, AccessType access);


    // statistics logging helpers
    std::uint64_t page_fault_count() const { return page_faults_; }
    std::uint64_t eviction_count() const { return evictions_; }
    std::uint64_t dirty_eviction_count() const { return dirty_evictions_; }
    std::uint64_t clean_eviction_count() const { return clean_evictions_; }
    std::uint64_t pages_loaded_from_zero() const { return loads_from_zero_; }
    std::uint64_t pages_loaded_from_swap() const { return loads_from_swap_; }

private:
    // helper methods for handle_page_fault
    std::optional<PFN> find_free_frame() const;
    void evict_frame(PFN victim_pfn);
    void load_page_into_frame(PFN pfn, bool load_from_swap, int swap_slot);
    void install_resident_mapping(PID pid, VPN vpn, PFN pfn, PageTableEntry& pte, bool still_on_swap);

    // dependencies
    PhysicalMemory& memory_;
    SwapManager& swap_;
    ClockReplacer& clock_;
    TLB& tlb_;
    std::array<Process*, constants::PROCESS_COUNT> processes_{};


    // statistics logging helpers
    std::uint64_t page_faults_{0};
    std::uint64_t evictions_{0};
    std::uint64_t dirty_evictions_{0};
    std::uint64_t clean_evictions_{0};
    std::uint64_t loads_from_zero_{0};
    std::uint64_t loads_from_swap_{0};
};

}  // namespace vm
