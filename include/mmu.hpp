#pragma once

#include "types.hpp"

#include <array>
#include <cstdint>
#include <optional>


/*


Where MMU sits in whole project: 

Entry point for VA -> PA translation

The MMU is piece of hardware ( simulated by this code ) whos only job is turn VA of a process into PA of a physical memory address 
It sits between the CPU ( simulated by Simulator ) and other parts of the system

Process can peform operations: ALLOC, READ, WRITE

For RD/WR:
    The MMU is the first thing called for VA->PA. The Simulator does not walk the TLB or PT itself for normal processes. 
For ALLOC:
    Independent of MMU. ALLOC is handled by Process directly. Only reserves virtual space, no VA->PA for data access yet


*/

namespace vm {

/*

Dependencies:

TLB: Fast path for VA->PA, MMU consults TLB for hits. On a hit it gets PFN without walking the PT, 
     and on miss it fills the TLB after the PT or fault.
Pager: slow path when TLB miss and PTE says page is not resident in RAM. MMU calls Pager's handle_page_fault to bring the page into a frame
PhysicalMemorty: Translation ends in a PA. RD/WR actually touch the byte array and update FrameInfo ( dirty, referenced )
Process: PTs and allocated regions are per-process. The MMU needs Process to check is_valid_virtual_address to verify VA is legal for this process, and to know which PID is translating


*/

class TLB;
class Pager;
class PhysicalMemory;
class Process;

class MMU {
public:
    MMU(TLB& tlb, Pager& pager, PhysicalMemory& memory);

    // called once at init by Simulator to set the process pointer for each PID
    void set_process(PID pid, Process* process);

    /// One translation attempt; counts as one memory access for stats.
    // calls resolve
    // generally not used ( because Process can only do ALLOC, READ, WRITE ), but left as a part of MMU's public API 
    // can be useful in verbose logging if implemented 
    std::optional<PA> translate(PID pid, VA va, AccessType access);

    // call resolve
    std::optional<Byte> read_byte(PID pid, VA va);
    bool write_byte(PID pid, VA va, Byte value);

    // statistics logging helpers
    std::uint64_t memory_access_count() const { return memory_accesses_; }
    std::uint64_t read_count() const { return reads_; }
    std::uint64_t write_count() const { return writes_; }

private:
    /*
    helper method: main translation logic, called by translate, read_byte, write_byte
    
    resolve(pid, va, access)
    │
    ├─ EARLY EXIT: Bad identity / bounds 
    │   ├─ pid out of range  → return nullopt
    │   ├─ processes_[pid] == nullptr  → return nullopt
    │   ├─ VA not in any allocated region (is_valid_virtual_address)  → return nullopt
    │   └─ PTE not allocated for this VPN  → return nullopt
    │
    ├─ SPLIT VA
    │   vpn = high bits of va, offset = low 8 bits (byte-in-page)
    │
    ├─ OBTAIN PFN (exactly one branch succeeds)
    │   │
    │   ├─ A) TLB HIT — lookup(pid, vpn) returns PFN
    │   │      → use that PFN (page already cached as translatable)
    │   │      → TLB already had the mapping; lookup refreshed LRU stamp inside TLB
    │   │
    │   ├─ B) TLB MISS + PAGE IN RAM — PTE present and frame_number set
    │   │      → PFN = pte.frame_number
    │   │      → tlb.insert(pid, vpn, pfn)  (fill TLB for next time)
    │   │
    │   └─ C) TLB MISS + PAGE NOT IN RAM — PTE not present (demand paging)
    │          → pfn = pager.handle_page_fault(pid, vpn, access)
    │          → tlb.insert(pid, vpn, pfn)
    │          (inside fault: free frame or Clock+evict, load zeros/swap, install PTE+FrameInfo)
    │
    ├─ AFTER PFN IS KNOWN (all branches merge)
    │   touch_mapping(pid, vpn, pfn, access)
    │   │   → PTE referenced = true
    │   │   → if Write: PTE dirty = true, FrameInfo dirty = true
    │   │   → FrameInfo referenced = true
    │   │
    │   return PA = (pfn << 8) | offset   (or nullopt only if exited above)
    │
    └─ (no explicit “else” after merge — success returns optional PA with value)

    */
    std::optional<PA> resolve(PID pid, VA va, AccessType access);

    /*
    Get's called only after successful translation, and the end of resolve method
    Purely for record reasons
    Marks that this virtual page (via its PTE) and this frame were used, so Clock sees "this page was touched recently"
    
    On WRITE: Sets referenced and dirty flag
    On READ: Sets referenced only flag 
    */
    void touch_mapping(PID pid, VPN vpn, PFN pfn, AccessType access);


    // dependencies
    TLB& tlb_;
    Pager& pager_;
    PhysicalMemory& memory_;
    std::array<Process*, constants::PROCESS_COUNT> processes_{};

    // statistics logging helpers
    std::uint64_t memory_accesses_{0};
    std::uint64_t reads_{0};
    std::uint64_t writes_{0};
};

}  // namespace vm
