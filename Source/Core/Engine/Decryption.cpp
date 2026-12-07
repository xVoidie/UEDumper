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
