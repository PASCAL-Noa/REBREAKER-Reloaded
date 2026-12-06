#include "Core/SaveNotifier.h"
#include <atomic>

namespace
{
    std::atomic<uint64_t> g_saveSequence{0};
    std::atomic<uint8_t>  g_lastSource{static_cast<uint8_t>(SaveSource::Unknown)};
}

void SaveNotifier::Notify(SaveSource source) noexcept
{
    g_lastSource.store(static_cast<uint8_t>(source), std::memory_order_relaxed);
    g_saveSequence.fetch_add(1u, std::memory_order_release);
}

uint64_t SaveNotifier::GetSequence() noexcept
{
    return g_saveSequence.load(std::memory_order_acquire);
}

SaveSource SaveNotifier::GetLastSource() noexcept
{
    return static_cast<SaveSource>(g_lastSource.load(std::memory_order_relaxed));
}

void SaveNotifier::ResetForTests() noexcept
{
    g_lastSource.store(static_cast<uint8_t>(SaveSource::Unknown), std::memory_order_relaxed);
    g_saveSequence.store(0u, std::memory_order_release);
}
