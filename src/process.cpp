#include "process.hpp"

#include "address.hpp"

#include <cassert>
#include <cstdint>

namespace vm {

Process::Process(PID pid, std::vector<Operation> operation_queue)
    : pid_(pid), operations_(std::move(operation_queue)) {}

bool Process::allocate_region(VA base, std::size_t size) {
    const auto range = vpn_range_for_region(base, size);
    if (!range) {
        return false;
    }
    page_table_.mark_range_allocated(range->first_inclusive, range->last_inclusive);
    regions_.push_back(AllocatedRegion{base, size});
    return true;
}

bool Process::is_valid_virtual_address(VA va) const {
    const std::uint32_t uva = va;
    for (AllocatedRegion const& r : regions_) {
        const std::uint32_t rb = r.base;
        const std::uint32_t end = rb + static_cast<std::uint32_t>(r.size);
        if (uva >= rb && uva < end) {
            return true;
        }
    }
    return false;
}

Operation const& Process::peek_next_operation() const {
    assert(has_next_operation());
    return operations_[next_op_];
}

void Process::advance_operation() {
    assert(has_next_operation());
    ++next_op_;
}

}  // namespace vm
