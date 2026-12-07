#pragma once

#include "Mcp/McpServer.hpp"
#include "Script/ScriptEngine.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>

namespace McpTools
{
	struct ExportContext
	{
		const Reflection::Database* database = nullptr;
		std::filesystem::path projectDirectory;
		uint64_t gWorldRva = 0;
	};

	using ExportProvider = std::function<ExportContext()>;

	void Register(McpServer& server, ScriptEngine& scriptEngine, ScriptEngine::ProcessProvider processProvider, ExportProvider exportProvider);
}
