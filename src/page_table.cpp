#include "page_table.hpp"

#include <cassert>
#include <cstdint>

namespace vm {

PageTableEntry& PageTable::at(VPN vpn) {
    return entries_[vpn];
}

PageTableEntry const& PageTable::at(VPN vpn) const {
    return entries_[vpn];
}

void PageTable::mark_allocated(VPN vpn) {
    PageTableEntry& e = at(vpn);
    e.allocated = true;
    e.present = false;
    e.in_swap = false;
    e.frame_number.reset();
    e.dirty = false;
    e.referenced = false;
    e.swap_slot.reset();
}

void PageTable::mark_range_allocated(VPN first_inclusive, VPN last_inclusive) {
    assert(first_inclusive <= last_inclusive);
    for (std::uint16_t v = first_inclusive; v <= last_inclusive; ++v) {
        mark_allocated(static_cast<VPN>(v));
    }
}

void PageTable::clear_entry(VPN vpn) {
    at(vpn) = PageTableEntry{};
}

void PageTable::set_referenced(VPN vpn, bool value) {
    at(vpn).referenced = value;
}

void PageTable::set_dirty(VPN vpn, bool value) {
    at(vpn).dirty = value;
}

}  // namespace vm
