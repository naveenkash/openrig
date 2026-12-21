#pragma once

#include "engine/LockFree.h"

namespace openrig::engine {

// The audio thread must never free memory. Objects it is done with go into
// the retire bin; the message thread calls collect() to delete them.
class RetireBin
{
public:
    ~RetireBin() { collect(); }

    // Audio thread. Returns false if the bin is full: the caller must keep the
    // object and try again on a later block.
    template <typename T>
    [[nodiscard]] bool retire(T* object) noexcept
    {
        if (object == nullptr)
            return true;
        return queue.push({object, [](void* p) { delete static_cast<T*>(p); }});
    }

    // Message thread (or any non-audio thread).
    int collect() noexcept
    {
        int count = 0;
        Item item;
        while (queue.pop(item))
        {
            item.deleter(item.object);
            ++count;
        }
        return count;
    }

private:
    struct Item
    {
        void* object;
        void (*deleter)(void*);
    };
    SpscQueue<Item, 256> queue;
};

} // namespace openrig::engine
