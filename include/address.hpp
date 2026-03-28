#pragma once

#include "types.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace vm {

// describes which virtual pages are covered by a region
// each process has its own virtual address space, divided into logical regions
// each region is a contiguous block of virtual pages
// first_inclusive and last_inclusive are the first and last virtual pages in the region ( inclusive )
// for example, allocate 600 bytes starting at 0x1000 returns a VpnStruct 
// with the first_inclusive set to 0x10 and the last_inclusive set to 0x12 
struct VpnRange {
    VPN first_inclusive;
    VPN last_inclusive;
};

/// Byte offset within a virtual page (low 8 bits of VA).
// return word bits from the virtual address, which are the last 8 bits
constexpr Byte offset_from_va(VA va) noexcept {
    return static_cast<Byte>(va & constants::OFFSET_MASK);
}

/// Virtual page number (high 8 bits of VA).
// return page number bits from the virtual address, which are the first 8 bits
constexpr VPN vpn_from_va(VA va) noexcept {
    return static_cast<VPN>((va >> constants::OFFSET_BITS) & constants::VPN_MASK);
}

/// Rebuild VA from VPN and offset (inverse of vpn_from_va / offset_from_va).
// rebuild the virtual address from the page number and the offset
constexpr VA va_from_vpn_offset(VPN vpn, Byte offset) noexcept {
    return static_cast<VA>((static_cast<VA>(vpn) << constants::OFFSET_BITS) |
                           static_cast<VA>(offset));
}

/// Byte offset within a physical frame (low 8 bits of PA).
// return word bits from the physical address, which are the last 8 bits
constexpr Byte offset_from_pa(PA pa) noexcept {
    return static_cast<Byte>(pa & constants::OFFSET_MASK);
}

/// Physical frame number (bits 8..11 of PA).
// return frame number bits from the physical address, which are the first 4 bits
constexpr PFN pfn_from_pa(PA pa) noexcept {
    return static_cast<PFN>((pa >> constants::OFFSET_BITS) & constants::PFN_MASK);
}

/// Build PA from frame number and offset. Caller must ensure `offset < PAGE_SIZE` and `pfn < FRAME_COUNT`.
// rebuild the physical address from the frame number and the offset
constexpr PA pa_from_pfn_offset(PFN pfn, Byte offset) noexcept {
    return static_cast<PA>((static_cast<PA>(pfn) << constants::OFFSET_BITS) |
                           static_cast<PA>(offset));
}

/// Inclusive VPN range covering addresses in [base, base + size). Empty `size` or out-of-range span → nullopt.
// function that turns a virtual region (base + size) into the first and last VPN region region touches
// process wants to allocate a region of virtual pages, and we need to know which VPNs are covered by that region
// tiny example: base = 0x1000, size = 600 bytes 
//               end = 0x1000 + 600 = 4696 
//               last_byte = 4695
//               VPN of 0x1000 is 0x10, VPN of 4695 is 0x12
//               so the region covers VPNs 0x10 to 0x12
constexpr std::optional<VpnRange> vpn_range_for_region(VA base, std::size_t size) noexcept {
    if (size == 0) { // if size is 0, the region is empty, so we return nullopt
        return std::nullopt;
    }
    // end is the first virtual address pass this region, using wider integer avoids overlow
    const auto end = static_cast<std::uint32_t>(base) + static_cast<std::uint32_t>(size);
    if (end > 65536u) { // virtual addresses are 16 bits, if the region would exceed 65536, we return nullopt
        return std::nullopt;
    }
    const VA last_byte = static_cast<VA>(end - 1u); 
    return VpnRange{vpn_from_va(base), vpn_from_va(last_byte)}; // return the first and last VPN that the region touches
}

// --- sanity checks (spec §6 and example region 0x1000, 600 bytes → VPNs 0x10..0x12)
// all of these are just checking that the functions work as expected during compile time
static_assert(vpn_from_va(0x2A7F) == 0x2A);
static_assert(offset_from_va(0x2A7F) == 0x7F);
static_assert(va_from_vpn_offset(0x2A, 0x7F) == 0x2A7F);

static_assert(pfn_from_pa(0x97F) == 9);
static_assert(offset_from_pa(0x97F) == 0x7F);
static_assert(pa_from_pfn_offset(9, 0x7F) == 0x97F);

static_assert([] {
    const auto r = vpn_range_for_region(0x1000, 600);
    return r.has_value() && r->first_inclusive == 0x10 && r->last_inclusive == 0x12;
}());

static_assert([] {
    const VA va = 0x1234;
    return va_from_vpn_offset(vpn_from_va(va), offset_from_va(va)) == va;
}());

static_assert([] {
    const PA pa = static_cast<PA>(0x0BCDu & 0xFFFu);  // 12-bit PA
    return pa_from_pfn_offset(pfn_from_pa(pa), offset_from_pa(pa)) == pa;
}());

}  // namespace vm
