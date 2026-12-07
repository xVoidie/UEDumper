#include "Script/ScriptEngine.hpp"

#include "Core/Base/Logger.hpp"
#include "Script/GameBindings.hpp"

#include <sol/sol.hpp>

#include <format>
#include <string_view>

struct ScriptEngine::LuaState
{
	sol::state lua;
	std::string output;
};

namespace
{
	constexpr int hookInstructionInterval = 10000;
	constexpr size_t maximumReadLength = 1 << 20;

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

	void AppendUtf8(std::string& text, const uint32_t codePoint)
	{
		if (codePoint < 0x80)
		{
			text += static_cast<char>(codePoint);
		}
		else if (codePoint < 0x800)
		{
			text += static_cast<char>(0xC0 | (codePoint >> 6));
			text += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
		else if (codePoint < 0x10000)
		{
			text += static_cast<char>(0xE0 | (codePoint >> 12));
			text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
			text += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
		else
		{
			text += static_cast<char>(0xF0 | (codePoint >> 18));
			text += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
			text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
			text += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
	}

	std::string Utf16ToUtf8(const std::u16string_view wideText)
	{
		std::string text;
		text.reserve(wideText.size());

		for (size_t index = 0; index < wideText.size(); index++)
		{
			uint32_t codePoint = wideText[index];

			const bool isHighSurrogate = codePoint >= 0xD800 && codePoint <= 0xDBFF;

			if (isHighSurrogate && index + 1 < wideText.size())
			{
				const uint32_t lowSurrogate = wideText[index + 1];

				if (lowSurrogate >= 0xDC00 && lowSurrogate <= 0xDFFF)
				{
					codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (lowSurrogate - 0xDC00);
					index++;
				}
			}

			AppendUtf8(text, codePoint);
		}

		return text;
	}

	sol::table ModuleTable(sol::state_view lua, const Module& module)
	{
		return lua.create_table_with(
		    "Name", module.name, "Path", module.path, "Base", module.baseAddress, "Size", module.size);
	}

	using AttachedProcess = std::function<const Process&()>;

	template <typename T>
	void BindValueAccess(sol::table& processTable, const std::string& typeName, const AttachedProcess& attachedProcess)
	{
		processTable.set_function(
		    "Read" + typeName, [attachedProcess](const uint64_t address)
		    { return attachedProcess().Read<T>(address); });

		processTable.set_function(
		    "Write" + typeName, [attachedProcess](const uint64_t address, const T value)
		    { return attachedProcess().Write(address, value); });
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

	lua.set_function(
	    "Hex", [](const uint64_t value, const sol::optional<int> width)
	    { return std::format("0x{:0{}X}", value, width.value_or(0)); });

	const AttachedProcess attachedProcess = [this]() -> const Process&
	{
		const Process* process = processProvider ? processProvider() : nullptr;

		if (!process)
			throw std::runtime_error("no process is attached");

		return *process;
	};

	auto processTable = lua.create_named_table("Process");

	processTable.set_function(
	    "IsAttached", [this]()
	    { return processProvider && processProvider() != nullptr; });

	processTable.set_function("Id", [attachedProcess]()
	                          { return attachedProcess().Id(); });
	processTable.set_function("Name", [attachedProcess]()
	                          { return attachedProcess().Name(); });
	processTable.set_function("Base", [attachedProcess]()
	                          { return attachedProcess().MainModule().baseAddress; });

	processTable.set_function(
	    "MainModule", [attachedProcess](sol::this_state state)
	    { return ModuleTable(state, attachedProcess().MainModule()); });

	processTable.set_function(
	    "Modules",
	    [attachedProcess](sol::this_state state)
	    {
		    sol::state_view lua(state);
		    auto modules = lua.create_table();

		    for (const auto& module : attachedProcess().Modules())
			    modules.add(ModuleTable(lua, module));

		    return modules;
	    });

	processTable.set_function(
	    "FindModule",
	    [attachedProcess](sol::this_state state, const std::string& name) -> sol::object
	    {
		    for (const auto& module : attachedProcess().Modules())
		    {
			    if (module.name == name)
				    return ModuleTable(state, module);
		    }

		    return sol::lua_nil;
	    });

	BindValueAccess<uint8_t>(processTable, "U8", attachedProcess);
	BindValueAccess<uint16_t>(processTable, "U16", attachedProcess);
	BindValueAccess<uint32_t>(processTable, "U32", attachedProcess);
	BindValueAccess<uint64_t>(processTable, "U64", attachedProcess);
	BindValueAccess<int8_t>(processTable, "I8", attachedProcess);
	BindValueAccess<int16_t>(processTable, "I16", attachedProcess);
	BindValueAccess<int32_t>(processTable, "I32", attachedProcess);
	BindValueAccess<int64_t>(processTable, "I64", attachedProcess);
	BindValueAccess<float>(processTable, "Float", attachedProcess);
	BindValueAccess<double>(processTable, "Double", attachedProcess);
	BindValueAccess<uint64_t>(processTable, "Pointer", attachedProcess);

	processTable.set_function(
	    "ReadBytes",
	    [attachedProcess](const uint64_t address, const size_t count)
	    {
		    std::string bytes(std::min(count, maximumReadLength), '\0');
		    attachedProcess().Read(address, bytes.data(), bytes.size());

		    return bytes;
	    });

	processTable.set_function(
	    "ReadString",
	    [attachedProcess](const uint64_t address, const sol::optional<size_t> maximumLength)
	    {
		    std::string text(std::min(maximumLength.value_or(256), maximumReadLength), '\0');
		    attachedProcess().Read(address, text.data(), text.size());

		    text.resize(std::char_traits<char>::length(text.c_str()));

		    return text;
	    });

	processTable.set_function(
	    "ReadWideString",
	    [attachedProcess](const uint64_t address, const sol::optional<size_t> maximumLength)
	    {
		    std::u16string wideText(std::min(maximumLength.value_or(256), maximumReadLength), u'\0');
		    attachedProcess().Read(address, wideText.data(), wideText.size() * sizeof(char16_t));

		    wideText.resize(std::char_traits<char16_t>::length(wideText.c_str()));

		    return Utf16ToUtf8(wideText);
	    });

	processTable.set_function(
	    "WriteBytes", [attachedProcess](const uint64_t address, const std::string& bytes)
	    { return attachedProcess().Write(address, bytes.data(), bytes.size()); });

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
