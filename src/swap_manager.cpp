#include "swap_manager.hpp"

#include <cassert>
#include <cstring>

namespace vm {

int SwapManager::allocate_slot() {
    slots_.emplace_back();
    return static_cast<int>(slots_.size() - 1);
}

void SwapManager::write_page(int slot_index, Byte const* src) {
    assert(src != nullptr);
    assert(slot_index >= 0);
    assert(static_cast<std::size_t>(slot_index) < slots_.size());
    std::memcpy(slots_[static_cast<std::size_t>(slot_index)].data(), src, constants::PAGE_SIZE);
    ++disk_writes_;
}

void SwapManager::read_page(int slot_index, Byte* dst) {
    assert(dst != nullptr);
    assert(slot_index >= 0);
    assert(static_cast<std::size_t>(slot_index) < slots_.size());
    std::memcpy(dst, slots_[static_cast<std::size_t>(slot_index)].data(), constants::PAGE_SIZE);
    ++disk_reads_;
}

}  // namespace vm
