#include "simulator.hpp"

#include <iostream>

namespace vm {

std::vector<Operation> Simulator::demo_workload_for(PID pid) {
    std::vector<Operation> ops;
    // Three virtual pages per process (0x1000..0x1200); 8*3 = 24 pages > 16 frames → evictions + swap.
    ops.push_back({OperationType::Alloc, 0x1000, 700, 0});
    ops.push_back({OperationType::Read, 0x1000, 0, 0});
    ops.push_back({OperationType::Read, 0x1100, 0, 0});
    ops.push_back({OperationType::Read, 0x1200, 0, 0});
    ops.push_back({OperationType::Write, 0x1005, 0, static_cast<Byte>(static_cast<int>(pid) * 3 + 7)});
    ops.push_back({OperationType::Read, 0x1005, 0, 0});
    return ops;
}

Simulator::Simulator(bool verbose)
    : memory_(),
      swap_(),
      clock_(memory_),
      tlb_(),
      pager_(memory_, swap_, clock_, tlb_),
      mmu_(tlb_, pager_, memory_),
      verbose_(verbose) {
    for (PID i = 0; i < constants::PROCESS_COUNT; ++i) {
        processes_[i] = std::make_unique<Process>(i, demo_workload_for(i));
        pager_.set_process(i, processes_[i].get());
        mmu_.set_process(i, processes_[i].get());
    }
}

void Simulator::run() {
    while (true) {
        bool progressed = false;
        for (PID pid = 0; pid < constants::PROCESS_COUNT; ++pid) {
            Process& proc = *processes_[pid];
            if (!proc.has_next_operation()) {
                continue;
            }
            progressed = true;
            Operation const& op = proc.peek_next_operation();

            if (verbose_) {
                std::cout << "[PID " << static_cast<int>(pid) << "] op=";
                switch (op.type) {
                    case OperationType::Alloc:
                        std::cout << "ALLOC va=0x" << std::hex << op.va << " size=" << std::dec
                                  << op.alloc_size << '\n';
                        break;
                    case OperationType::Read:
                        std::cout << "READ va=0x" << std::hex << op.va << std::dec << '\n';
                        break;
                    case OperationType::Write:
                        std::cout << "WRITE va=0x" << std::hex << op.va << " val=" << std::dec
                                  << static_cast<int>(op.write_value) << '\n';
                        break;
                }
            }

            switch (op.type) {
                case OperationType::Alloc:
                    (void)proc.allocate_region(op.va, op.alloc_size);
                    break;
                case OperationType::Read:
                    (void)mmu_.read_byte(pid, op.va);
                    break;
                case OperationType::Write:
                    (void)mmu_.write_byte(pid, op.va, op.write_value);
                    break;
            }

            proc.advance_operation();
        }
        if (!progressed) {
            break;
        }
    }
}

void Simulator::print_report() const {
    std::cout << "\n========== Virtual Memory Simulator — report ==========\n\n";

    std::cout << "Memory (MMU)\n";
    std::cout << "  total accesses: " << mmu_.memory_access_count() << '\n';
    std::cout << "  reads:          " << mmu_.read_count() << '\n';
    std::cout << "  writes:         " << mmu_.write_count() << '\n';

    std::cout << "\nTLB\n";
    std::cout << "  lookups:  " << tlb_.total_lookups() << '\n';
    std::cout << "  hits:     " << tlb_.hits() << '\n';
    std::cout << "  misses:   " << tlb_.misses() << '\n';
    std::cout << "  hit rate: " << (tlb_.hit_rate() * 100.0) << "%\n";

    std::cout << "\nPaging (Pager)\n";
    std::cout << "  page faults:              " << pager_.page_fault_count() << '\n';
    std::cout << "  evictions:                " << pager_.eviction_count() << '\n';
    std::cout << "  dirty evictions:          " << pager_.dirty_eviction_count() << '\n';
    std::cout << "  clean evictions:          " << pager_.clean_eviction_count() << '\n';
    std::cout << "  pages loaded (zero-fill):" << pager_.pages_loaded_from_zero() << '\n';
    std::cout << "  pages loaded (swap):      " << pager_.pages_loaded_from_swap() << '\n';

    std::cout << "\nSwap (simulated disk)\n";
    std::cout << "  disk reads:  " << swap_.disk_reads() << '\n';
    std::cout << "  disk writes: " << swap_.disk_writes() << '\n';
    std::cout << "  swap slots:  " << swap_.slot_count() << '\n';

    std::cout << "\n========================================================\n";
}

}  // namespace vm
