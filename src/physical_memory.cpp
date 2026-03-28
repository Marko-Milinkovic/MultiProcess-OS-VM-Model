#include "physical_memory.hpp"

#include "address.hpp"

#include <cassert>
#include <cstring>

namespace vm {

PhysicalMemory::PhysicalMemory() {
    for (std::size_t i = 0; i < frames_.size(); ++i) {
        frames_[i] = FrameInfo{};
    }
}

std::size_t PhysicalMemory::pa_to_linear_offset(PA pa) {
    const PFN pfn = pfn_from_pa(pa);
    const Byte offset = offset_from_pa(pa);
    assert(pfn < constants::FRAME_COUNT);
    assert(offset < constants::PAGE_SIZE);
    return static_cast<std::size_t>(pfn) * constants::PAGE_SIZE + static_cast<std::size_t>(offset);
}

Byte PhysicalMemory::read_byte(PA pa) const {
    const std::size_t i = pa_to_linear_offset(static_cast<PA>(pa & 0xFFFu));
    return storage_[i];
}

void PhysicalMemory::write_byte(PA pa, Byte value) {
    const std::size_t i = pa_to_linear_offset(static_cast<PA>(pa & 0xFFFu));
    storage_[i] = value;
}

PA PhysicalMemory::frame_base_pa(PFN pfn) const {
    assert(pfn < constants::FRAME_COUNT);
    return pa_from_pfn_offset(pfn, 0);
}

void PhysicalMemory::copy_page_into_frame(PFN pfn, Byte const* src) {
    assert(pfn < constants::FRAME_COUNT);
    assert(src != nullptr);
    Byte* const dst = storage_.data() + static_cast<std::size_t>(pfn) * constants::PAGE_SIZE;
    std::memcpy(dst, src, constants::PAGE_SIZE);
}

void PhysicalMemory::copy_page_out_of_frame(PFN pfn, Byte* dst) const {
    assert(pfn < constants::FRAME_COUNT);
    assert(dst != nullptr);
    Byte const* const src = storage_.data() + static_cast<std::size_t>(pfn) * constants::PAGE_SIZE;
    std::memcpy(dst, src, constants::PAGE_SIZE);
}

FrameInfo& PhysicalMemory::frame_info(PFN pfn) {
    assert(pfn < constants::FRAME_COUNT);
    return frames_[pfn];
}

FrameInfo const& PhysicalMemory::frame_info(PFN pfn) const {
    assert(pfn < constants::FRAME_COUNT);
    return frames_[pfn];
}

}  // namespace vm
