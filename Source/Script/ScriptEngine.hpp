#pragma once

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
	using ProcessProvider = std::function<const Process*()>;

	explicit ScriptEngine(ProcessProvider processProvider);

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
	std::chrono::milliseconds timeLimit{ 5000 };
	std::unique_ptr<LuaState> luaState;
};
