#include "tlb.hpp"

#include <cassert>
#include <limits>

namespace vm {

std::optional<PFN> TLB::lookup(PID pid, VPN vpn) {
    ++lookups_;
    for (TLBEntry& e : entries_) {
        if (e.valid && e.pid == pid && e.vpn == vpn) {
            ++hits_;
            e.last_used = ++next_stamp_;
            return e.pfn;
        }
    }
    ++misses_;
    return std::nullopt;
}

void TLB::insert(PID pid, VPN vpn, PFN pfn) {
    for (TLBEntry& e : entries_) {
        if (e.valid && e.pid == pid && e.vpn == vpn) {
            e.pfn = pfn;
            e.last_used = ++next_stamp_;
            return;
        }
    }

    for (TLBEntry& e : entries_) {
        if (!e.valid) {
            e.valid = true;
            e.pid = pid;
            e.vpn = vpn;
            e.pfn = pfn;
            e.last_used = ++next_stamp_;
            return;
        }
    }

    std::size_t victim = 0;
    std::uint64_t oldest = std::numeric_limits<std::uint64_t>::max();
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        assert(entries_[i].valid);
        if (entries_[i].last_used < oldest) {
            oldest = entries_[i].last_used;
            victim = i;
        }
    }
    TLBEntry& v = entries_[victim];
    v.pid = pid;
    v.vpn = vpn;
    v.pfn = pfn;
    v.last_used = ++next_stamp_;
}

void TLB::invalidate(PID pid, VPN vpn) {
    for (TLBEntry& e : entries_) {
        if (e.valid && e.pid == pid && e.vpn == vpn) {
            e.valid = false;
            return;
        }
    }
}

double TLB::hit_rate() const {
    if (lookups_ == 0) {
        return 0.0;
    }
    return static_cast<double>(hits_) / static_cast<double>(lookups_);
}

}  // namespace vm
