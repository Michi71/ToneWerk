// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// allocation_counter.h - counts what operator new hands out on this thread, for the real-time tests
#pragma once

namespace test
{
class AllocationCounter
{
public:
    AllocationCounter(); // starts counting on this thread
    ~AllocationCounter();
    int count() const;
};
} // namespace test
