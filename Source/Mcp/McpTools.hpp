#pragma once

#include "Core/Engine/EngineConfig.hpp"
#include "Core/Export/ExportOptions.hpp"
#include "Mcp/McpServer.hpp"
#include "Script/ScriptEngine.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <unordered_map>

namespace McpTools
{
	struct SessionContext
	{
		bool busy = false;
		Engine* engine = nullptr;
		const EngineConfig* config = nullptr;
		const Reflection::Database* database = nullptr;
		const std::unordered_map<uint32_t, std::string>* names = nullptr;
		std::filesystem::path projectDirectory;
		std::filesystem::path configDirectory;
		ExportOptions exportOptions;
		std::function<void()> reloadConfig;
	};

	using SessionProvider = std::function<SessionContext()>;

	void Register(McpServer& server, ScriptEngine& scriptEngine, ScriptEngine::ProcessProvider processProvider, SessionProvider sessionProvider);

	void RegisterDumpTools(McpServer& server, ScriptEngine::ProcessProvider processProvider, SessionProvider sessionProvider);

	[[nodiscard]] const Process& RequireProcess(const ScriptEngine::ProcessProvider& processProvider);

	[[nodiscard]] const Reflection::Database& RequireDatabase(const SessionContext& context);

	[[nodiscard]] uint64_t ParseAddress(const nlohmann::json& value);
}
