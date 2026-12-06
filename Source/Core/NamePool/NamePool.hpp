#pragma once

#include "Core/Engine/EngineVersion.hpp"
#include "Core/NamePool/FName.hpp"
#include "Core/NamePool/NamePoolLayout.hpp"
#include "Core/System/Process.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>

class NamePool
{
public:
	using Decryptor = std::function<void(std::string& name)>;

	NamePool(const Process& process, uint64_t address, const NamePoolLayout& layout, EngineVersion version, bool casePreservingName);

	[[nodiscard]] uint64_t Address() const { return address; }

	[[nodiscard]] const NamePoolLayout& Layout() const { return layout; }

	[[nodiscard]] const std::string& Resolve(uint32_t index);

	[[nodiscard]] std::string ToString(const FName& name);

	void SetDecryptor(Decryptor decryptor);

	void ClearCache();

	[[nodiscard]] const std::unordered_map<uint32_t, std::string>& CachedNames() const { return cache; }

private:
	[[nodiscard]] std::string ReadPoolEntry(uint32_t index) const;

	[[nodiscard]] std::string ReadLegacyEntry(uint32_t index) const;

	const Process& process;
	uint64_t address = 0;
	NamePoolLayout layout;
	bool usesLegacyArray = false;
	bool casePreservingName = false;
	Decryptor decryptor;
	std::unordered_map<uint32_t, std::string> cache;
};
