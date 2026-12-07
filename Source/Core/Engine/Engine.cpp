#include "Core/Engine/Engine.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Detection/LayoutDetection.hpp"
#include "Core/Detection/ProcessEventDetection.hpp"
#include "Core/Objects/UClass.hpp"
#include "Core/System/PatternScanner.hpp"

#include <cstring>
#include <format>
#include <vector>

Engine::Engine(const Process& process, EngineConfig config, MemberOffsets offsets, NamePool names, ObjectArray objects) : process(process), config(std::move(config)), offsets(std::move(offsets)), names(std::move(names)),
                                                                                                                          objects(std::move(objects))
{
}

std::optional<uint64_t> Engine::ResolveOffset(const Process& process, const OffsetLocation& offset)
{
	if (offset.rva)
		return process.MainModule().baseAddress + offset.rva;

	if (offset.signature.empty())
		return std::nullopt;

	const auto pattern = BytePattern::Parse(offset.signature);
	if (!pattern)
	{
		Logger::Log(LogLevel::Error, "ENGINE", "%s: \"%s\" isn't a valid signature", offset.name.c_str(), offset.signature.c_str());
		return std::nullopt;
	}

	const PatternScanner scanner(process);

	const auto match = scanner.Find(*pattern);
	if (!match)
	{
		Logger::Log(LogLevel::Error, "ENGINE", "%s: the signature wasn't found in the main module", offset.name.c_str());
		return std::nullopt;
	}

	if (offset.resolve == OffsetResolve::Direct)
		return match;

	return scanner.FollowRelative(*match, offset.displacementOffset, offset.instructionSize);
}

uint64_t Engine::ResolveRva(const EngineConfig& config, const Process* process, const std::string& offsetName)
{
	const auto* offset = config.FindOffset(offsetName);
	if (!offset)
		return 0;

	if (!process)
		return offset->rva;

	const auto address = ResolveOffset(*process, *offset);
	if (!address)
		return 0;

	return *address - process->MainModule().baseAddress;
}

std::expected<std::unique_ptr<Engine>, std::string> Engine::Create(const Process& process, EngineConfig config, std::shared_ptr<Decryption> decryption)
{
	const auto* gNamesOffset = config.FindOffset("GNames");
	const auto* gObjectsOffset = config.FindOffset("GObjects");

	if (!gNamesOffset || !gNamesOffset->IsSet())
		return std::unexpected("GNames isn't set in the engine config.");

	if (!gObjectsOffset || !gObjectsOffset->IsSet())
		return std::unexpected("GObjects isn't set in the engine config.");

	const auto gNamesLocation = ResolveOffset(process, *gNamesOffset);
	if (!gNamesLocation)
		return std::unexpected("GNames couldn't be resolved.");

	const auto gObjectsLocation = ResolveOffset(process, *gObjectsOffset);
	if (!gObjectsLocation)
		return std::unexpected("GObjects couldn't be resolved.");

	const auto gNames = decryption ? decryption->Apply(DecryptionPoint::GNamesAddress, *gNamesLocation, *gNamesLocation) : *gNamesLocation;
	const auto gObjects = decryption ? decryption->Apply(DecryptionPoint::GObjectsAddress, *gObjectsLocation, *gObjectsLocation) : *gObjectsLocation;

	Logger::Log(
	    LogLevel::Info, "ENGINE", "GNames at 0x%llX, GObjects at 0x%llX", static_cast<unsigned long long>(gNames),
	    static_cast<unsigned long long>(gObjects));

	auto detectionSummary = LayoutDetection::Run(process, gNames, gObjects, config);

	auto offsets = MemberOffsets::Compute(config);

	const auto unknownOverrides = offsets.ApplyOverrides(config.memberOffsetOverrides);

	if (!unknownOverrides.empty())
	{
		std::string names;

		for (const auto& name : unknownOverrides)
			names += (names.empty() ? "" : ", ") + name;

		return std::unexpected(std::format("Unknown member offsets in the engine config: {}", names));
	}

	auto objects = ObjectArray::Read(process, gObjects, config.objectArray, decryption.get());
	if (!objects)
		return std::unexpected(objects.error());

	NamePool names(process, gNames, config.namePool, config.features.casePreservingName, decryption.get());

	std::unique_ptr<Engine> engine(
	    new Engine(process, std::move(config), std::move(offsets), std::move(names), std::move(*objects)));

	if (decryption)
	{
		const auto unknownHooks = decryption->Bind(engine->offsets);

		if (!unknownHooks.empty())
		{
			std::string hookNames;

			for (const auto& name : unknownHooks)
				hookNames += (hookNames.empty() ? "" : ", ") + name;

			return std::unexpected(std::format("Unknown decryption hooks: {}", hookNames));
		}

		engine->decryption = std::move(decryption);
	}

	engine->detectionSummary = std::move(detectionSummary);
	engine->processEventIndex = engine->config.processEventIndex;

	if (engine->processEventIndex < 0)
		engine->processEventIndex = ProcessEventDetection::FindIndex(*engine).value_or(-1);

	return engine;
}

FName Engine::ReadName(const uint64_t address) const
{
	std::vector<uint8_t> nameBytes(static_cast<size_t>(offsets.name.record.size));
	process.Read(address, nameBytes.data(), nameBytes.size());

	return DecodeName(nameBytes.data(), address);
}

FName Engine::ReadName(const uint64_t objectAddress, const int& offset) const
{
	const uint64_t nameAddress = objectAddress + offset;

	std::vector<uint8_t> nameBytes(static_cast<size_t>(offsets.name.record.size));
	process.Read(nameAddress, nameBytes.data(), nameBytes.size());

	if (decryption && nameBytes.size() >= sizeof(uint64_t))
	{
		uint64_t rawName = 0;
		std::memcpy(&rawName, nameBytes.data(), sizeof(rawName));

		rawName = decryption->ApplyMember(offset, rawName, nameAddress);
		std::memcpy(nameBytes.data(), &rawName, sizeof(rawName));
	}

	return DecodeName(nameBytes.data(), nameAddress);
}

FName Engine::DecodeName(const uint8_t* bytes, const uint64_t address) const
{
	auto name = FName::Decode(bytes, offsets.name);

	if (!decryption)
		return name;

	const auto& nameOffsets = offsets.name;

	if (nameOffsets.comparisonIndex >= 0)
		name.comparisonIndex = decryption->ApplyMember(nameOffsets.comparisonIndex, name.comparisonIndex, address + nameOffsets.comparisonIndex);

	if (nameOffsets.number >= 0)
		name.number = decryption->ApplyMember(nameOffsets.number, name.number, address + nameOffsets.number);

	if (nameOffsets.displayIndex >= 0)
		name.displayIndex = decryption->ApplyMember(nameOffsets.displayIndex, name.displayIndex, address + nameOffsets.displayIndex);
	else
		name.displayIndex = name.comparisonIndex;

	return name;
}

UObject Engine::ObjectAt(const int32_t index)
{
	return UObject(this, objects.ObjectAddress(index));
}

void Engine::ForEachObject(const std::function<void(const UObject& object)>& visit)
{
	for (const auto objectAddress : objects.ReadAllObjectAddresses())
	{
		if (objectAddress)
			visit(UObject(this, objectAddress));
	}
}

std::optional<UObject> Engine::FindObject(const std::string_view fullName)
{
	for (const auto objectAddress : objects.ReadAllObjectAddresses())
	{
		const UObject object(this, objectAddress);

		if (objectAddress && object.FullName() == fullName)
			return object;
	}

	return std::nullopt;
}

std::optional<UClass> Engine::FindClass(const std::string_view className)
{
	for (const auto objectAddress : objects.ReadAllObjectAddresses())
	{
		const UObject object(this, objectAddress);

		if (!objectAddress || object.NameString() != className)
			continue;

		if (object.Class().NameString() == "Class")
			return object.As<UClass>();
	}

	return std::nullopt;
}
