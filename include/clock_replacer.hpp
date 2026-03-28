#pragma once

#include "replacement_policy.hpp"
#include "types.hpp"

#include <functional>

/*

Conceptually part of OS Memory Manager

In my RAM, there are only 16 frames.

When a page fault happens and every frame already holds some page, it must reuse a frame. 
That means evicting whatever is in that frame now ( possibly after writing it to swap if it is dirty ), 
and replacing it with the new page loaded from swap.

ClockReplacer answers the question: which frame should be the next victim? ( simillar to LRU in TLB )

So ClockReplacer is a helper used by the Pager ( OS ) in the scenario where RAM is full and must evict a page.

So what algorithm uses ClockReplacer? [Clock/Second-chance algorithm]
Idea: each resident page ( each frame that is in use ) has a referenced bit meaning: 
      "this page has been used recently" [set on access by the MMU path]
      
      if referenced == 1: the page was touched recently -> give it a second chance: 
                                                           clear the bit and skip it for now ( maybe it will be used again soon )
      if refrenced == 0: nobody has marked it since we last cleared it -> reasonable victim, evict this frame
So ClockReplacer is not random, it prefers pages that look cold, and it is much cheaper than LRU 

What the "clock hand is"? [Circular array of frames]
     imagine the 16 frames laid out in a circle: indices 0,1,2,, ..., 15 and then back to 0 
     the clock hand is "which frame index we are looking at right now"

ONE STEP OF THE ALGORITHM:
    1. look at the frame under the clock hand
    2. if that frame is free ( no page loaded ): it is not victim candidate, move hand to next frame
    3. if it is in use and referenced == 1: clear the bit and move hand to next frame ( second chance )
    4. if it is in use and referenced == 0: this is the victim, return its PFN ( cold frame found )
    5. move hand to next frame ( circular wrap-around )
 */

namespace vm {

class PhysicalMemory;

/// Second-chance (Clock) replacement over the 16 physical frames. Skips free frames.
class ClockReplacer : public ReplacementPolicy {
public:
    explicit ClockReplacer(PhysicalMemory& memory); // no implicit conversion allowed ( do not use this ctor for silent, automatic conversions )

    /// When Clock clears a frame's `referenced` bit, call this so the owning PTE stays in sync (Pager registers this).
    // It srores a callback function inside ClockReplacer 
    // whenever select_victim gives second chance, this callback is also called 
    // purpose: keep the PTE's referenced bit in sync with the frame's referenced bit
    // The clock directly edits only PhysicalMemory's FrameInfo, the PTE still has its own referenced bit,
    // and this callback hook is the bridge: when the clock clears the frame bit, clear the PTE bit for that mapping too
    void set_referenced_clear_hook(std::function<void(PID, VPN)> hook);
    /*
    
    resident mapping is referenced in two views: [same semantics in both views, just different components update it]
    - stored per-VPN (PTE) -> ClockReplacer only sees this view
    - stored per-PFN (FrameInfo) -> MMU sees this view
    so different components can update the referenced bit independently, hence referenced bit must be kept in sync using this hook
    
    */


    /// Returns PFN of a resident frame to evict. Advances the clock hand. Requires at least one non-free frame.
    PFN select_victim();

private:
    PhysicalMemory& memory_;
    PFN hand_{0}; // index of the frame under the clock hand
    std::function<void(PID, VPN)> pte_referenced_clear_{}; // callback function to clear the referenced bit in the PTE
};

}  // namespace vm
