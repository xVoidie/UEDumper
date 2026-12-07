#include "Script/ScriptEngine.hpp"

#include "Core/Base/Logger.hpp"
#include "Script/GameBindings.hpp"
#include "Script/ProcessBindings.hpp"

#include <sol/sol.hpp>

struct ScriptEngine::LuaState
{
	sol::state lua;
	std::string output;
};

namespace
{
	constexpr int hookInstructionInterval = 10000;

	thread_local std::chrono::steady_clock::time_point scriptDeadline;

	void StopWhenOverTime(lua_State* luaState, lua_Debug*)
	{
		if (std::chrono::steady_clock::now() > scriptDeadline)
			luaL_error(luaState, "the script ran longer than its time limit and was stopped");
	}

	std::string ToDisplayString(lua_State* luaState, const int index)
	{
		size_t length = 0;
		const char* text = luaL_tolstring(luaState, index, &length);

		std::string result(text, length);
		lua_pop(luaState, 1);

		return result;
	}

	std::string JoinArguments(const sol::variadic_args& arguments)
	{
		std::string line;

		for (const auto& argument : arguments)
		{
			if (!line.empty())
				line += '\t';

			line += ToDisplayString(argument.lua_state(), argument.stack_index());
		}

		return line;
	}
}

ScriptEngine::ScriptEngine(ProcessProvider processProvider, GameProvider gameProvider) : processProvider(std::move(processProvider)), gameProvider(std::move(gameProvider))
{
	CreateState();
}

ScriptEngine::~ScriptEngine() = default;

void ScriptEngine::Reset()
{
	CreateState();
}

void ScriptEngine::CreateState()
{
	luaState = std::make_unique<LuaState>();

	auto& lua = luaState->lua;
	auto& output = luaState->output;

	lua.open_libraries(
	    sol::lib::base, sol::lib::coroutine, sol::lib::string, sol::lib::table, sol::lib::math, sol::lib::utf8);

	lua.set_function(
	    "print", [&output](const sol::variadic_args arguments)
	    {
		    output += JoinArguments(arguments);
		    output += '\n'; });

	lua.set_function(
	    "Log", [&output](const sol::variadic_args arguments)
	    {
		    const auto message = JoinArguments(arguments);

		    Logger::Log(LogLevel::Info, "LUA", "%s", message.c_str());

		    output += message;
		    output += '\n'; });

	ProcessBindings::Register(lua, processProvider);

	GameBindings::Register(lua, gameProvider);
}

ScriptResult ScriptEngine::Run(const std::string& code, const std::string& chunkName)
{
	auto& lua = luaState->lua;

	luaState->output.clear();
	scriptDeadline = std::chrono::steady_clock::now() + timeLimit;

	lua_sethook(lua.lua_state(), &StopWhenOverTime, LUA_MASKCOUNT, hookInstructionInterval);

	auto result = lua.safe_script(code, sol::script_pass_on_error, chunkName);

	lua_sethook(lua.lua_state(), nullptr, 0, 0);

	ScriptResult scriptResult;
	scriptResult.output = std::move(luaState->output);
	scriptResult.succeeded = result.valid();

	if (!result.valid())
	{
		const sol::error error = result;
		scriptResult.error = error.what();

		return scriptResult;
	}

	for (int index = 0; index < result.return_count(); index++)
	{
		if (index > 0)
			scriptResult.returnValue += '\t';

		scriptResult.returnValue += ToDisplayString(lua.lua_state(), result.stack_index() + index);
	}

	return scriptResult;
}
