#pragma once

#include "Mcp/McpServer.hpp"
#include "Script/ScriptEngine.hpp"

namespace McpTools
{
	void Register(McpServer& server, ScriptEngine& scriptEngine, ScriptEngine::ProcessProvider processProvider);
}
