#include "support/AllocationGuard.h"

#include <cstdlib>
#include <new>

namespace {
thread_local int guardDepth = 0;
thread_local std::size_t allocCount = 0;
thread_local std::size_t freeCount = 0;

void noteAlloc() noexcept
{
    if (guardDepth > 0)
        ++allocCount;
}

void noteFree(void* p) noexcept
{
    if (p != nullptr && guardDepth > 0)
        ++freeCount;
}

void* allocate(std::size_t size)
{
    noteAlloc();
    if (void* p = std::malloc(size == 0 ? 1 : size))
        return p;
    throw std::bad_alloc();
}

void* allocateAligned(std::size_t size, std::align_val_t align)
{
    noteAlloc();
    const auto a = static_cast<std::size_t>(align);
    const std::size_t rounded = ((size == 0 ? 1 : size) + a - 1) / a * a;
#if defined(_WIN32)
    if (void* p = _aligned_malloc(rounded, a))
        return p;
#else
    if (void* p = std::aligned_alloc(a, rounded))
        return p;
#endif
    throw std::bad_alloc();
}

void release(void* p) noexcept
{
    noteFree(p);
    std::free(p);
}

void releaseAligned(void* p) noexcept
{
    noteFree(p);
#if defined(_WIN32)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
} // namespace

namespace openrig::test {

AllocationGuard::AllocationGuard() noexcept : startAllocs(allocCount), startFrees(freeCount) { ++guardDepth; }
AllocationGuard::~AllocationGuard() { --guardDepth; }
std::size_t AllocationGuard::allocations() const noexcept { return allocCount - startAllocs; }
std::size_t AllocationGuard::deallocations() const noexcept { return freeCount - startFrees; }

} // namespace openrig::test

// Replacement global allocation functions (all standard forms).
void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
    try
    {
        return allocate(size);
    }
    catch (...)
    {
        return nullptr;
    }
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
    try
    {
        return allocate(size);
    }
    catch (...)
    {
        return nullptr;
    }
}
void* operator new(std::size_t size, std::align_val_t a) { return allocateAligned(size, a); }
void* operator new[](std::size_t size, std::align_val_t a) { return allocateAligned(size, a); }
void* operator new(std::size_t size, std::align_val_t a, const std::nothrow_t&) noexcept
{
    try
    {
        return allocateAligned(size, a);
    }
    catch (...)
    {
        return nullptr;
    }
}
void* operator new[](std::size_t size, std::align_val_t a, const std::nothrow_t&) noexcept
{
    try
    {
        return allocateAligned(size, a);
    }
    catch (...)
    {
        return nullptr;
    }
}

void operator delete(void* p) noexcept { release(p); }
void operator delete[](void* p) noexcept { release(p); }
void operator delete(void* p, std::size_t) noexcept { release(p); }
void operator delete[](void* p, std::size_t) noexcept { release(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { release(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { release(p); }
void operator delete(void* p, std::align_val_t) noexcept { releaseAligned(p); }
void operator delete[](void* p, std::align_val_t) noexcept { releaseAligned(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { releaseAligned(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { releaseAligned(p); }
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { releaseAligned(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { releaseAligned(p); }
