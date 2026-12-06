#include "MDKImports.h"

#if __has_include("GameInfo.hpp")
#include "GameInfo.hpp"
#define MDK_HAS_GAME_INFO 1
#else
#define MDK_HAS_GAME_INFO 0
#endif

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <string>
#include <string_view>
#include <thread>

namespace
{
	struct Options
	{
		std::string process;
		uint64_t gWorldRva = 0;
		uint64_t worldAddress = 0;
		int frames = 1;
		int intervalMilliseconds = 1000;
		int maximumActors = 10;
	};

	void PrintUsage()
	{
		std::puts("Usage: MDKTest [options]");
		std::puts("");
		std::puts("  --process <name|pid>  Process to attach to");
		std::puts("  --gworld <rva>        GWorld offset from the main module, in hex");
		std::puts("  --world <address>     Read this UWorld address instead of GWorld, in hex");
		std::puts("  --frames <count>      Frames to read (default 1)");
		std::puts("  --interval <ms>       Delay between frames (default 1000)");
		std::puts("  --actors <count>      Actors to list per frame (default 10)");
		std::puts("  -h, --help            Show this help");
	}

	bool ParseNumber(std::string_view text, uint64_t& value, int base)
	{
		if (base == 16 && (text.starts_with("0x") || text.starts_with("0X")))
			text.remove_prefix(2);

		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, base);

		return !text.empty() && error == std::errc() && end == text.data() + text.size();
	}

	bool ParseOptions(const int argumentCount, char** arguments, Options& options)
	{
#if MDK_HAS_GAME_INFO
		options.process = GameInfo::processName;
		options.gWorldRva = GameInfo::gWorldRva;
#endif

		for (int index = 1; index < argumentCount; index++)
		{
			const std::string_view argument = arguments[index];

			if (argument == "-h" || argument == "--help")
				return false;

			if (index + 1 >= argumentCount)
			{
				std::fprintf(stderr, "%s needs a value\n", arguments[index]);
				return false;
			}

			const std::string_view value = arguments[++index];
			uint64_t number = 0;

			if (argument == "--process")
				options.process = value;
			else if (argument == "--gworld" && ParseNumber(value, number, 16))
				options.gWorldRva = number;
			else if (argument == "--world" && ParseNumber(value, number, 16))
				options.worldAddress = number;
			else if (argument == "--frames" && ParseNumber(value, number, 10))
				options.frames = static_cast<int>(number);
			else if (argument == "--interval" && ParseNumber(value, number, 10))
				options.intervalMilliseconds = static_cast<int>(number);
			else if (argument == "--actors" && ParseNumber(value, number, 10))
				options.maximumActors = static_cast<int>(number);
			else
			{
				std::fprintf(stderr, "Invalid option %s %s\n", arguments[index - 1], arguments[index]);
				return false;
			}
		}

		if (options.process.empty())
		{
			std::fputs("No process given. Use --process.\n", stderr);
			return false;
		}

		if (!options.gWorldRva && !options.worldAddress)
		{
			std::fputs("No GWorld offset given. Use --gworld or --world.\n", stderr);
			return false;
		}

		return true;
	}

	template <typename Object>
	uint64_t Address(const Object* object)
	{
		return reinterpret_cast<uint64_t>(object);
	}

	template <typename Component>
	void PrintLocation(const Component* componentPointer)
	{
		if constexpr (requires(const Component& component) { component.template RelativeLocation<FVector>(); })
		{
			const auto component = MDKHandler::Get<Component, UObject>(componentPointer);
			const auto location = component.template RelativeLocation<FVector>();

			std::printf("      Location        %.1f %.1f %.1f\n", static_cast<double>(location.X()), static_cast<double>(location.Y()), static_cast<double>(location.Z()));
		}
	}

	template <typename Pawn>
	void PrintPawn(const Pawn* pawnPointer)
	{
		std::printf("    Pawn              0x%llX\n", static_cast<unsigned long long>(Address(pawnPointer)));

		if (!pawnPointer)
			return;

		const auto pawn = MDKHandler::Get<Pawn, UObject>(pawnPointer);
		const auto* rootComponent = pawn.template RootComponent<USceneComponent*>();

		std::printf("      RootComponent   0x%llX\n", static_cast<unsigned long long>(Address(rootComponent)));

		if (rootComponent)
			PrintLocation(rootComponent);
	}

	template <typename GameInstance>
	void PrintLocalPlayer(const GameInstance* gameInstancePointer)
	{
		const auto localPlayers = MDKHandler::ReadSingle<GameInstance, TArray<ULocalPlayer*>>(gameInstancePointer, &GameInstance::LocalPlayers);

		std::printf("  LocalPlayers        %d\n", localPlayers.Num());

		const auto* localPlayer = localPlayers.Get(0);
		if (!localPlayer)
			return;

		const auto* playerController = MDKHandler::ReadSingle<UPlayer, APlayerController*>(localPlayer, &UPlayer::PlayerController);

		std::printf("  PlayerController    0x%llX\n", static_cast<unsigned long long>(Address(playerController)));

		if (!playerController)
			return;

		const auto controller = MDKHandler::Get<APlayerController, UObject>(playerController);

		PrintPawn(controller.template AcknowledgedPawn<APawn*>());
	}

	template <typename Level>
	void PrintActors(const Level& level, const int maximumActors)
	{
		if constexpr (requires { level.template Actors<TArray<AActor*>>(); })
		{
			const auto actors = level.template Actors<TArray<AActor*>>();

			std::printf("  Actors              %d\n", actors.Num());

			const auto shownActors = actors.ReadRange(0, std::min(maximumActors, actors.Num()));

			for (size_t index = 0; index < shownActors.size(); index++)
				std::printf("    [%zu] 0x%llX\n", index, static_cast<unsigned long long>(Address(shownActors[index])));
		}
		else
			std::puts("  Actors              not in this MDK (ULevel::Actors was not found when dumping)");
	}

	template <typename World>
	void PrintWorld(const World& world, const Options& options)
	{
		std::printf("UWorld                0x%llX\n", static_cast<unsigned long long>(world.Address()));

		const auto* levelPointer = world.template PersistentLevel<ULevel*>();

		std::printf("  PersistentLevel     0x%llX\n", static_cast<unsigned long long>(Address(levelPointer)));

		if (levelPointer)
			PrintActors(MDKHandler::Get<ULevel, UObject>(levelPointer), options.maximumActors);

		const auto* gameInstance = world.template OwningGameInstance<UGameInstance*>();

		std::printf("  OwningGameInstance  0x%llX\n", static_cast<unsigned long long>(Address(gameInstance)));

		if (gameInstance)
			PrintLocalPlayer(gameInstance);
	}
}

int main(int argumentCount, char** arguments)
{
	Options options;

	if (!ParseOptions(argumentCount, arguments, options))
	{
		PrintUsage();
		return 1;
	}

	const auto attached = Memory::Attach(options.process);

	if (!attached)
	{
		std::fprintf(stderr, "Couldn't attach to %s: %s\n", options.process.c_str(), Memory::Describe(attached.error()));
		return 1;
	}

	std::printf("Attached to %s (PID %u), base 0x%llX\n\n", Memory::ProcessName().c_str(), Memory::ProcessId(), static_cast<unsigned long long>(Memory::BaseAddress()));

	for (int frame = 0; frame < options.frames; frame++)
	{
		MDKHandler::NewFrame();

		const uint64_t readsBefore = Memory::ReadCount();
		const uint64_t worldAddress = options.worldAddress ? options.worldAddress : Memory::Read<uint64_t>(Memory::BaseAddress() + options.gWorldRva);

		const auto world = MDKHandler::Get<UWorld, UObject>(worldAddress);

		if (!world)
			std::printf("GWorld 0x%llX could not be read\n", static_cast<unsigned long long>(worldAddress));
		else
			PrintWorld(world, options);

		std::printf("\nFrame %d: %llu reads, %zu cached objects\n\n", frame + 1, static_cast<unsigned long long>(Memory::ReadCount() - readsBefore), MDKHandler::CacheSize());

		if (frame + 1 < options.frames)
			std::this_thread::sleep_for(std::chrono::milliseconds(options.intervalMilliseconds));
	}

	Memory::Detach();
	return 0;
}
