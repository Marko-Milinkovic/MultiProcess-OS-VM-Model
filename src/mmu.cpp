#include "mmu.hpp"

#include "address.hpp"
#include "pager.hpp"
#include "physical_memory.hpp"
#include "process.hpp"
#include "tlb.hpp"

#include <cassert>

namespace vm {

MMU::MMU(TLB& tlb, Pager& pager, PhysicalMemory& memory)
    : tlb_(tlb), pager_(pager), memory_(memory) {}

void MMU::set_process(PID pid, Process* process) {
    assert(pid < constants::PROCESS_COUNT);
    processes_[pid] = process;
}

void MMU::touch_mapping(PID pid, VPN vpn, PFN pfn, AccessType access) {
    Process* const proc = processes_[pid];
    assert(proc != nullptr);

    proc->page_table().set_referenced(vpn, true);
    if (access == AccessType::Write) {
        proc->page_table().set_dirty(vpn, true);
    }

    FrameInfo& fi = memory_.frame_info(pfn);
    fi.referenced = true;
    if (access == AccessType::Write) {
        fi.dirty = true;
    }
}

std::optional<PA> MMU::resolve(PID pid, VA va, AccessType access) {
    if (pid >= constants::PROCESS_COUNT) {
        return std::nullopt;
    }

    Process* const proc = processes_[pid];
    if (proc == nullptr) {
        return std::nullopt;
    }

    const VPN vpn = vpn_from_va(va);
    const Byte offset = offset_from_va(va);

    if (!proc->is_valid_virtual_address(va)) {
        return std::nullopt;
    }

    PageTableEntry& pte = proc->page_table().at(vpn);
    if (!pte.allocated) {
        return std::nullopt;
    }

    PFN pfn = 0;

    if (std::optional<PFN> const hit = tlb_.lookup(pid, vpn)) {
        pfn = *hit;
    } else if (pte.present && pte.frame_number.has_value()) {
        pfn = *pte.frame_number;
        tlb_.insert(pid, vpn, pfn);
    } else {
        pfn = pager_.handle_page_fault(pid, vpn, access);
        tlb_.insert(pid, vpn, pfn);
    }

    touch_mapping(pid, vpn, pfn, access);
    return pa_from_pfn_offset(pfn, offset);
}

std::optional<PA> MMU::translate(PID pid, VA va, AccessType access) {
    ++memory_accesses_;
    return resolve(pid, va, access);
}

std::optional<Byte> MMU::read_byte(PID pid, VA va) {
    ++memory_accesses_;
    ++reads_;
    std::optional<PA> const pa = resolve(pid, va, AccessType::Read);
    if (!pa) {
        return std::nullopt;
    }
    return memory_.read_byte(*pa);
}

bool MMU::write_byte(PID pid, VA va, Byte value) {
    ++memory_accesses_;
    ++writes_;
    std::optional<PA> const pa = resolve(pid, va, AccessType::Write);
    if (!pa) {
        return false;
    }
    memory_.write_byte(*pa, value);
    return true;
}

}  // namespace vm
