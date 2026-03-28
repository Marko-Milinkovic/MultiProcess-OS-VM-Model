#include "clock_replacer.hpp"

#include "physical_memory.hpp"

#include <cassert>
#include <cstddef>

namespace vm {

ClockReplacer::ClockReplacer(PhysicalMemory& memory) : memory_(memory) {}

void ClockReplacer::set_referenced_clear_hook(std::function<void(PID, VPN)> hook) {
    pte_referenced_clear_ = std::move(hook);
}

PFN ClockReplacer::select_victim() {
    // Enough steps to survive a full "clear all referenced" rotation plus pick a victim.
    const std::size_t max_steps = constants::FRAME_COUNT * 4;
    for (std::size_t step = 0; step < max_steps; ++step) {
        FrameInfo& fi = memory_.frame_info(hand_);

        if (fi.free) {
            hand_ = static_cast<PFN>((static_cast<std::size_t>(hand_) + 1) % constants::FRAME_COUNT);
            continue;
        }

        if (fi.referenced) {
            fi.referenced = false;
            if (pte_referenced_clear_ && fi.pid.has_value() && fi.vpn.has_value()) {
                pte_referenced_clear_(*fi.pid, *fi.vpn);
            }
            hand_ = static_cast<PFN>((static_cast<std::size_t>(hand_) + 1) % constants::FRAME_COUNT);
            continue;
        }

        const PFN victim = hand_;
        hand_ = static_cast<PFN>((static_cast<std::size_t>(hand_) + 1) % constants::FRAME_COUNT);
        return victim;
    }

    assert(false && "ClockReplacer::select_victim: no victim (all frames free?)");
    return 0;
}

}  // namespace vm
