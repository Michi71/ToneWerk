// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// AllocationCounter.cpp - replaces the global operator new of the test program (helpers/allocation_counter.h)
#include "helpers/allocation_counter.h"

#include <cstdlib>
#include <new>

namespace
{
thread_local bool counting = false;
thread_local int allocations = 0;
}

// new[] and the nothrow forms come here too (the standard library's defaults call this one)
void* operator new (std::size_t size)
{
    if (counting)
        ++allocations;
    if (void* p = std::malloc (size > 0 ? size : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace test
{
AllocationCounter::AllocationCounter()
{
    allocations = 0;
    counting = true;
}
AllocationCounter::~AllocationCounter() { counting = false; }
int AllocationCounter::count() const { return allocations; }
} // namespace test
