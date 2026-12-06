#pragma once

#include <atomic>
#include <cstdint>

struct DumpProgress
{
	std::atomic<int64_t> done = 0;
	std::atomic<int64_t> total = 0;
	std::atomic<int> phase = 0;
	std::atomic<bool> cancelRequested = false;

	void Begin(const int64_t newTotal)
	{
		done = 0;
		total = newTotal;
	}

	void BeginPhase(const int newPhase, const int64_t newTotal)
	{
		phase = newPhase;
		Begin(newTotal);
	}

	void Advance(const int64_t amount = 1) { done += amount; }

	void Finish() { done = total.load(); }

	[[nodiscard]] bool IsCancelled() const { return cancelRequested; }
};
