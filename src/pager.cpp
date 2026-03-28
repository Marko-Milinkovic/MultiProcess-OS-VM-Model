#include "pager.hpp"

#include "clock_replacer.hpp"
#include "physical_memory.hpp"
#include "process.hpp"
#include "swap_manager.hpp"
#include "tlb.hpp"

#include <cassert>
#include <array>

namespace vm {

Pager::Pager(PhysicalMemory& memory, SwapManager& swap, ClockReplacer& clock, TLB& tlb)
    : memory_(memory), swap_(swap), clock_(clock), tlb_(tlb) {
    clock_.set_referenced_clear_hook([this](PID pid, VPN vpn) {
        if (pid >= constants::PROCESS_COUNT) {
            return;
        }
        Process* const p = processes_[pid];
        if (p != nullptr) {
            p->page_table().set_referenced(vpn, false);
        }
    });
}

void Pager::set_process(PID pid, Process* process) {
    assert(pid < constants::PROCESS_COUNT);
    processes_[pid] = process;
}

std::optional<PFN> Pager::find_free_frame() const {
    for (std::size_t i = 0; i < constants::FRAME_COUNT; ++i) {
        const PFN pfn = static_cast<PFN>(i);
        if (memory_.frame_info(pfn).free) {
            return pfn;
        }
    }
    return std::nullopt;
}

void Pager::evict_frame(PFN victim_pfn) {
    FrameInfo& fi = memory_.frame_info(victim_pfn);
    assert(!fi.free);
    assert(fi.pid.has_value() && fi.vpn.has_value());

    const PID victim_pid = *fi.pid;
    const VPN victim_vpn = *fi.vpn;
    Process* const vp = processes_[victim_pid];
    assert(vp != nullptr);

    PageTableEntry& victim_pte = vp->page_table().at(victim_vpn);

    if (victim_pte.dirty) {
        int slot = 0;
        if (victim_pte.swap_slot.has_value()) {
            slot = *victim_pte.swap_slot;
        } else {
            slot = swap_.allocate_slot();
            victim_pte.swap_slot = slot;
        }

        std::array<Byte, constants::PAGE_SIZE> buf{};
        memory_.copy_page_out_of_frame(victim_pfn, buf.data());
        swap_.write_page(slot, buf.data());

        victim_pte.present = false;
        victim_pte.frame_number.reset();
        victim_pte.in_swap = true;
        victim_pte.dirty = false;
        victim_pte.referenced = false;
        ++dirty_evictions_;
    } else {
        victim_pte.present = false;
        victim_pte.frame_number.reset();
        victim_pte.dirty = false;
        victim_pte.referenced = false;
        if (!victim_pte.in_swap) {
            victim_pte.swap_slot.reset();
        }
        ++clean_evictions_;
    }

    tlb_.invalidate(victim_pid, victim_vpn);
}

void Pager::load_page_into_frame(PFN pfn, bool load_from_swap, int swap_slot_index) {
    std::array<Byte, constants::PAGE_SIZE> page{};
    if (load_from_swap) {
        assert(swap_slot_index >= 0);
        swap_.read_page(swap_slot_index, page.data());
        ++loads_from_swap_;
    } else {
        ++loads_from_zero_;
    }
    memory_.copy_page_into_frame(pfn, page.data());
}

void Pager::install_resident_mapping(PID pid, VPN vpn, PFN pfn, PageTableEntry& pte, bool still_on_swap) {
    pte.present = true;
    pte.frame_number = pfn;
    pte.referenced = true;
    pte.dirty = false;

    if (still_on_swap) {
        pte.in_swap = true;
    } else {
        pte.in_swap = false;
        pte.swap_slot.reset();
    }

    FrameInfo& fi = memory_.frame_info(pfn);
    fi.free = false;
    fi.pid = pid;
    fi.vpn = vpn;
    fi.dirty = false;
    fi.referenced = true;
}

PFN Pager::handle_page_fault(PID pid, VPN vpn, [[maybe_unused]] AccessType access) {
    ++page_faults_;

    Process* const proc = processes_[pid];
    assert(proc != nullptr);

    PageTableEntry& pte = proc->page_table().at(vpn);
    assert(pte.allocated);
    assert(!pte.present);

    const bool load_from_swap = pte.in_swap && pte.swap_slot.has_value();
    const int swap_slot = load_from_swap ? *pte.swap_slot : -1;

    PFN frame = 0;
    if (const std::optional<PFN> free_pf = find_free_frame()) {
        frame = *free_pf;
    } else {
        frame = clock_.select_victim();
        evict_frame(frame);
        ++evictions_;
    }

    load_page_into_frame(frame, load_from_swap, swap_slot);
    install_resident_mapping(pid, vpn, frame, pte, load_from_swap);
    return frame;
}

}  // namespace vm
