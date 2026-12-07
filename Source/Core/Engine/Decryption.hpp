#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class MemberOffsets;

enum class DecryptionPoint
{
	GObjectsObjects,
	GObjectsChunk,
	GObjectsItem,
	GObjectsNumElements,
	GObjectsMaxElements,
	GObjectsNumChunks,
	GNamesBlock,
	GNamesEntry,
	FNameHeader,
	GWorld,
	Count,
};

class Decryption
{
public:
	using ValueHook = std::function<uint64_t(uint64_t value, uint64_t address)>;

	using NameHook = std::function<std::string(std::string bytes, uint32_t index)>;

	static constexpr std::array<std::string_view, static_cast<size_t>(DecryptionPoint::Count)> pointNames{
		"GObjects.Objects",
		"GObjects.Chunk",
		"GObjects.Item",
		"GObjects.NumElements",
		"GObjects.MaxElements",
		"GObjects.NumChunks",
		"GNames.Block",
		"GNames.Entry",
		"FName.Header",
		"GWorld",
	};

	static constexpr std::string_view nameEntryHook = "FName.Entry";

	void SetHook(const std::string& name, ValueHook hook);

	void SetNameHook(NameHook hook);

	[[nodiscard]] std::vector<std::string> Bind(MemberOffsets& offsets);

	[[nodiscard]] std::vector<std::string> HookNames() const;

	[[nodiscard]] uint64_t Apply(const DecryptionPoint point, const uint64_t value, const uint64_t address) const
	{
		const auto& hook = points[static_cast<size_t>(point)];

		return hook ? hook(value, address) : value;
	}

	template <typename T>
	[[nodiscard]] T ApplyMember(const int& offsetField, T value, const uint64_t address) const
	{
		static_assert(sizeof(T) <= sizeof(uint64_t), "member hooks work on values of up to 8 bytes");

		if (memberHooks.empty())
			return value;

		const auto found = memberHooks.find(&offsetField);
		if (found == memberHooks.end())
			return value;

		uint64_t raw = 0;
		std::memcpy(&raw, &value, sizeof(T));

		raw = found->second(raw, address);
		std::memcpy(&value, &raw, sizeof(T));

		return value;
	}

	[[nodiscard]] bool HasNameHook() const { return static_cast<bool>(nameHook); }

	[[nodiscard]] std::string ApplyName(std::string bytes, const uint32_t index) const { return nameHook ? nameHook(std::move(bytes), index) : bytes; }

private:
	std::map<std::string, ValueHook> memberHooksByName;
	std::array<ValueHook, static_cast<size_t>(DecryptionPoint::Count)> points;
	std::unordered_map<const int*, ValueHook> memberHooks;
	NameHook nameHook;
};
