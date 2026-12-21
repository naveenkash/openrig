#pragma once

#include <cstddef>

namespace openrig::test {

// Counts heap allocations made on the current thread while a guard is active.
// The test runner replaces the global operator new/delete (see
// AllocationGuard.cpp), so any allocation inside processBlock is caught.
class AllocationGuard
{
public:
    AllocationGuard() noexcept;
    ~AllocationGuard();

    AllocationGuard(const AllocationGuard&) = delete;
    AllocationGuard& operator=(const AllocationGuard&) = delete;

    std::size_t allocations() const noexcept;
    std::size_t deallocations() const noexcept;

private:
    std::size_t startAllocs;
    std::size_t startFrees;
};

} // namespace openrig::test
