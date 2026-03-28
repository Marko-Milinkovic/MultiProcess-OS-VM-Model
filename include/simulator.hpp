#pragma once

#include "clock_replacer.hpp"
#include "mmu.hpp"
#include "pager.hpp"
#include "physical_memory.hpp"
#include "process.hpp"
#include "swap_manager.hpp"
#include "tlb.hpp"

#include <array>
#include <memory>
#include <vector>

/*

Project's Entry/Connecting Point: 
Simulator is the top-level class that owns all the other components and wires them together

On conceptual level, Simulator is the Control Unit of CPU 

It steps a script (ALLOC, READ, WRITE) for each fake process
It interleaves those steps in round-robin order simulating context switching between processes
It communicates with other simulated OS and hardware subsystems (RAM, TLB, Pager) mainly through MMU


*/

namespace vm {

/// Owns subsystems, wires processes, runs round-robin workloads, prints stats.
class Simulator {
public:

    /*
    Initializes, in the following order: 

    1. PhysicalMemory: 16x256 bytes of RAM , 16xFrameInfo structs for bookkeeping of each frame [free = True, pid/vpn = None, dirty = False, referenced = False]
    2. SwapManager: no swap slots yet
    3. ClockReplacer: holds a refference to PhysicalMemory, clock hand at 0, no PTE hook until Pager is constructed
    4. TLB: 8 invalid entries, lookup counters at 0 
    5. Pager: holds refference to previous 4 components, sets up PTE hook so Clock second-chance clears can also clear PTE referenced 
    6. MMU: holds references to TLB, Pager, RAM [both Pager's and MMU's processes lists are populated with nullptr at this point]
    
    7. Ctor body: processes + wiring
       - for each PID 0..7: 
          - create Process object with its workload***!!!***
          - set PID
          - implicitly construct PageTable for each process during Process constructor
          - wire Pager and MMU to those 7 processes 


    */
    explicit Simulator(bool verbose = false);


    // Main loop: runs round-robin workload for each process, prints stats at the end
    /*
    
    MAIN SIMULATION LOOP: KICKS OFF WHOLE PROJECT 
    Repeatedly walks all processes in PID order and lets each that still has work do exctly one operation,
    until a full pass does nothing [all processes finished]

    Outer while(true) loop: 
       - each iteration of this loop is one round of round-robin scheduling
         ( one scan of PID 0..7 ; each process that still has ops runs at most one op )
       - if no process ran an op, break and exit, all processes finished

    Inner for(pid = 0..7) loop: [one round-robin round]
      - get current round-robin order process by index pid 
      - if this process finished its script, skip it this round ( does not set progressed )
      - if this process still has operations, take one and execute it 
    
    */
    void run();
    void print_report() const;

private:
    /*
    
    6 Operations per process: 
        - ALLOC: 0x1000, size 700 bytes ( thre pages 0x10, 0x11, 0x12 )
        - READ: 0x1000
        - READ: 0x1100 
        - READ: 0x1200
        - WRITE: 0x1005, value pid * 3 + 7 [intentionally include pid so different processes leave different bytes]
        - READ: 0x1005 [intentionally check that the value written by the process is still there]

    With 700 bytes allocated, write operation, demo legally uses 3 pages per process, 24 pages total > 16 frames [RAM capacity] → evictions + swap required
    Meaning page faults, evictions, Clock second-chances, swap, TLB, all show up. 

    */
    static std::vector<Operation> demo_workload_for(PID pid);

    PhysicalMemory memory_;
    SwapManager swap_;
    ClockReplacer clock_;
    TLB tlb_;
    Pager pager_;
    MMU mmu_;
    std::array<std::unique_ptr<Process>, constants::PROCESS_COUNT> processes_{};
    bool verbose_{false};
    
};

}  // namespace vm
