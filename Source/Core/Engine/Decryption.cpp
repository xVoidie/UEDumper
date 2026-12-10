#include "Core/Engine/Decryption.hpp"

#include "Core/Layout/MemberOffsets.hpp"

#include <algorithm>

void Decryption::SetHook(const std::string& name, ValueHook hook)
{
	const auto point = std::ranges::find(pointNames, name);

	if (point != pointNames.end())
	{
		points[static_cast<size_t>(point - pointNames.begin())] = std::move(hook);
		return;
	}

	memberHooksByName[name] = std::move(hook);
}

void Decryption::SetNameHook(NameHook hook)
{
	nameHook = std::move(hook);
}

void Decryption::SetResolveHook(ResolveHook hook)
{
	resolveHook = std::move(hook);
}

void Decryption::SetCharacterHook(CharacterHook hook)
{
	characterHook = std::move(hook);
}

void Decryption::BeginMemoizing() const
{
	const std::scoped_lock lock(memoMutex);

	memoDepth++;
	memoizing = true;
}

void Decryption::EndMemoizing() const
{
	const std::scoped_lock lock(memoMutex);

	if (--memoDepth > 0)
		return;

	memoizing = false;
	memo.clear();
	characterMemo.clear();
}

void Decryption::ApplyCharacters(std::vector<uint64_t>& characters, const bool wide) const
{
	constexpr uint64_t fieldLimit = 0x10000;

	const uint64_t length = characters.size();

	std::vector<uint64_t> missingCharacters;
	std::vector<uint64_t> missingPositions;
	std::vector<uint64_t> missingKeys;

	const auto memoKey = [length, wide](const uint64_t character, const uint64_t position)
	{
		return character | (position << 16) | (length << 32) | (static_cast<uint64_t>(wide) << 48);
	};

	const bool memoizable = memoizing && length < fieldLimit;

	{
		const std::scoped_lock lock(memoMutex);

		for (uint64_t position = 0; position < length; position++)
		{
			const uint64_t character = characters[position];

			if (memoizable && character < fieldLimit)
			{
				if (const auto found = characterMemo.find(memoKey(character, position)); found != characterMemo.end())
				{
					characters[position] = found->second;
					continue;
				}
			}

			missingCharacters.push_back(character);
			missingPositions.push_back(position);
		}
	}

	if (missingCharacters.empty())
		return;

	for (size_t index = 0; index < missingCharacters.size(); index++)
		missingKeys.push_back(missingCharacters[index] < fieldLimit ? memoKey(missingCharacters[index], missingPositions[index]) : 0);

	characterHook(missingCharacters, missingPositions, length, wide);

	const std::scoped_lock lock(memoMutex);

	for (size_t index = 0; index < missingCharacters.size(); index++)
	{
		characters[missingPositions[index]] = missingCharacters[index];

		if (memoizable && missingKeys[index] != 0)
			characterMemo.emplace(missingKeys[index], missingCharacters[index]);
	}
}

uint64_t Decryption::CallMemberHook(const ValueHook& hook, const int* offsetField, const uint64_t value, const uint64_t address) const
{
	constexpr size_t maximumMemoSize = 1 << 22;

	if (!memoizing)
		return hook(value, address);

	const MemoKey key{ offsetField, value, address };

	{
		const std::scoped_lock lock(memoMutex);

		if (const auto found = memo.find(key); found != memo.end())
			return found->second;
	}

	const uint64_t result = hook(value, address);

	const std::scoped_lock lock(memoMutex);

	if (memo.size() >= maximumMemoSize)
		memo.clear();

	memo.emplace(key, result);

	return result;
}

bool Decryption::SetFindHook(const std::string& name, FindHook hook)
{
	if (std::ranges::find(findHookNames, name) == findHookNames.end())
		return false;

	findHooks[name] = std::move(hook);
	return true;
}

std::optional<uint64_t> Decryption::Find(const std::string_view name) const
{
	const auto found = findHooks.find(name);
	if (found == findHooks.end())
		return std::nullopt;

	return found->second();
}

std::vector<std::string> Decryption::Bind(MemberOffsets& offsets)
{
	memberHooks.clear();

	std::vector<std::string> unknownNames;

	for (const auto& [memberPath, hook] : memberHooksByName)
	{
		bool bound = false;

		offsets.ForEach(
		    [&](const std::string_view className, const std::string_view memberName, int& offset)
		    {
			    const bool matches = memberPath.size() == className.size() + 1 + memberName.size() && memberPath.starts_with(className) &&
				                     memberPath[className.size()] == '.' && memberPath.ends_with(memberName);

			    if (!matches)
				    return;

			    memberHooks[&offset] = hook;
			    bound = true;
		    });

		if (!bound)
			unknownNames.push_back(memberPath);
	}

	return unknownNames;
}

std::vector<std::string> Decryption::HookNames() const
{
	std::vector<std::string> names;

	for (size_t index = 0; index < points.size(); index++)
	{
		if (points[index])
			names.emplace_back(pointNames[index]);
	}

	for (const auto& [memberPath, hook] : memberHooksByName)
		names.push_back(memberPath);

	if (nameHook)
		names.emplace_back(nameEntryHook);

	if (resolveHook)
		names.emplace_back(resolveHookName);

	if (characterHook)
		names.emplace_back(characterHookName);

	for (const auto& [name, hook] : findHooks)
		names.push_back("Find " + name);

	return names;
}
