#pragma once

#include "page_table.hpp"
#include "types.hpp"

#include <cstddef>
#include <vector>

namespace vm {

/// Half-open [base, base + size) region reserved by ALLOC.
struct AllocatedRegion {
    VA base{};
    std::size_t size{0};
};

/// One scripted step for the simulator (workload trace).
// theres' no real "program" running inside each simulated process, only a script of steps
// each Operation is one line of that script ( like one instruction in a program ), one thing the process 
// does when the Simulator runs its turn in round-robin order
// Also, this struct will be used as tagged record: same container holds the whole trace
// type selects which other fields are meaningful
struct Operation { 
    OperationType type{OperationType::Alloc}; // either reserve memory (ALLOC), read from a virtual address (READ), or write to a virtual address (WRITE)
    VA va{}; // Used for every OperationType: 
             //   - ALLOC: base virtual address of the region to allocate
             //   - READ: virtual address to read from
             //   - WRITE: virtual address to write to
    std::size_t alloc_size{0};  // Only for ALLOC: size of the region to allocate
    Byte write_value{0};          // Only for WRITE: value to write to the virtual address
};

class Process {
public:
    Process(PID pid, std::vector<Operation> operation_queue);

    PID pid() const { return pid_; }

    PageTable& page_table() { return page_table_; }
    PageTable const& page_table() const { return page_table_; }

    std::vector<AllocatedRegion> const& allocated_regions() const { return regions_; }

    /// ALLOC: mark covered VPNs in the page table and record the region. Returns false if invalid (e.g. size 0, VA range overflow).
    // will be called when OperationType is ALLOC by the Simulator
    bool allocate_region(VA base, std::size_t size);

    /// True iff `va` lies in some allocated region (for MMU bounds checks before translation).
    bool is_valid_virtual_address(VA va) const; // checks va against all allocated regions in regions_

    bool has_next_operation() const { return next_op_ < operations_.size(); }

    /// Precondition: has_next_operation(), check if there is another operation to execute ( process finished )
    Operation const& peek_next_operation() const;

    /// Advance past the next operation after the simulator has executed it.
    void advance_operation();

private:
    PID pid_; // process ID, used to identify the process in the Simulator [0-7]
              // MMU and TLB tag translations by (pid, vpn)
    PageTable page_table_; // page table for this process
    std::vector<AllocatedRegion> regions_; // list of allocated regions for this process
                                           // list of every ALLOC this process has done
                                           // each entry is [base,  base + size )
    std::vector<Operation> operations_; // the full script of operations for this process, the Simulator will walk through this list one by one
    std::size_t next_op_{0}; // index of the next operation to execute ( initially 0, will be incremented by one each time advance_operation is called )
};

}  // namespace vm
