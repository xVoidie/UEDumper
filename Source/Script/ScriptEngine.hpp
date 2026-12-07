#pragma once

#include "Core/Engine/Engine.hpp"
#include "Core/Reflection/Database.hpp"
#include "Core/System/Process.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <string>

struct ScriptResult
{
	bool succeeded = false;
	std::string output;
	std::string returnValue;
	std::string error;
};

class ScriptEngine
{
public:
	struct GameContext
	{
		Engine* engine = nullptr;
		const Reflection::Database* database = nullptr;
		uint64_t generation = 0;
	};

	using ProcessProvider = std::function<const Process*()>;

	using GameProvider = std::function<GameContext()>;

	explicit ScriptEngine(ProcessProvider processProvider, GameProvider gameProvider = {});

	ScriptEngine(const ScriptEngine&) = delete;

	ScriptEngine& operator=(const ScriptEngine&) = delete;

	~ScriptEngine();

	ScriptResult Run(const std::string& code, const std::string& chunkName = "script");

	void Reset();

	void SetTimeLimit(std::chrono::milliseconds limit) { timeLimit = limit; }

private:
	struct LuaState;

	void CreateState();

	ProcessProvider processProvider;
	GameProvider gameProvider;
	std::chrono::milliseconds timeLimit{ 5000 };
	std::unique_ptr<LuaState> luaState;
};
