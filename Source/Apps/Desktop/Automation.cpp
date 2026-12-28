#include "Apps/Desktop/Automation.hpp"

#include "Apps/Desktop/Platform/Window.hpp"
#include "Apps/Desktop/Session.hpp"
#include "Apps/Desktop/Settings.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/DumpWindow.hpp"
#include "Mcp/McpServer.hpp"
#include "Mcp/McpTools.hpp"
#include "Script/ScriptEngine.hpp"

#include <format>
#include <memory>

namespace
{
	constexpr int minimumPort = 1024;
	constexpr int maximumPort = 65535;

	std::unique_ptr<ScriptEngine> scriptEngine;
	std::unique_ptr<McpServer> mcpServer;
	Rml::String mcpError;

	const Process* AttachedProcess()
	{
		return State::process ? &*State::process : nullptr;
	}

	ScriptEngine::GameContext CurrentGame()
	{
		if (Session::IsBusy() || !Session::HasDump() || !Session::GetEngine())
			return {};

		return { Session::GetEngine(), &Session::Database(), Session::DumpGeneration() };
	}

	McpTools::SessionContext CurrentSession()
	{
		if (Session::IsBusy())
		{
			const auto& progress = Session::Progress();

			return { .busy = true, .status = std::format("Working: step {} of 4, {} of {}.", progress.phase.load() + 1, progress.done.load(), progress.total.load()) };
		}

		McpTools::SessionContext context;
		context.engine = Session::GetEngine();
		context.config = context.engine ? &context.engine->Config() : &Session::Config();
		context.configDirectory = Session::ConfigDirectory();
		context.reloadConfig = []
		{
			if (!State::process)
				return;

			Session::LoadConfigFor(*State::process);
			State::Model().DirtyAllVariables();
		};

		if (const auto* problem = Session::DumpProblem())
		{
			context.problem = problem;
			context.setup = &Session::DumpSetup();
			context.applyFix = &Session::ApplyFix;
			context.continueDump = &DumpWindow::Continue;
		}

		if (!Session::HasDump())
			return context;

		context.database = &Session::Database();
		context.names = &Session::Names();
		context.projectDirectory = Session::ProjectDirectory();
		context.exportOptions = Settings::exportOptions;

		return context;
	}

	Rml::String McpAddress()
	{
		return std::format("http://127.0.0.1:{}/mcp", mcpServer ? mcpServer->Port() : 0);
	}

	void ApplyMcpSetting()
	{
		mcpError.clear();

		if (!Settings::mcpEnabled)
		{
			mcpServer->Stop();
			return;
		}

		if (Settings::mcpPort < minimumPort || Settings::mcpPort > maximumPort)
		{
			mcpServer->Stop();
			mcpError = std::format("The port has to be between {} and {}.", minimumPort, maximumPort);
			return;
		}

		const auto port = static_cast<uint16_t>(Settings::mcpPort);

		if (mcpServer->IsRunning() && mcpServer->Port() == port)
			return;

		if (!mcpServer->Start(port))
			mcpError = std::format("Couldn't listen on port {}. Another program may be using it.", port);
	}

	void DirtyMcpStatus()
	{
		State::Dirty("mcp_running");
		State::Dirty("mcp_status");
		State::Dirty("mcp_error");
	}
}

void Automation::Bind(Rml::DataModelConstructor& constructor)
{
	constructor.Bind("mcp_enabled", &Settings::mcpEnabled);
	constructor.Bind("mcp_port", &Settings::mcpPort);
	constructor.Bind("mcp_error", &mcpError);

	constructor.BindFunc("mcp_running", [](Rml::Variant& value) { value = mcpServer && mcpServer->IsRunning(); });

	constructor.BindFunc("mcp_status", [](Rml::Variant& value)
	{
		if (!mcpError.empty())
			value = mcpError;
		else if (mcpServer && mcpServer->IsRunning())
			value = "Listening on " + McpAddress();
		else
			value = Rml::String("Off");
	});

	constructor.BindEventCallback("copy_mcp_address", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { State::CopyText(McpAddress(), "Copied the MCP address"); });
}

void Automation::Initialize()
{
	scriptEngine = std::make_unique<ScriptEngine>(&AttachedProcess, &CurrentGame);
	mcpServer = std::make_unique<McpServer>();

	mcpServer->SetWakeCallback(&Window::Wake);
	McpTools::Register(*mcpServer, *scriptEngine, &AttachedProcess, &CurrentSession);

	ApplyMcpSetting();
	DirtyMcpStatus();
}

void Automation::Update(Rml::DataModelHandle model)
{
	if (mcpServer)
		mcpServer->Poll();

	if (model.IsVariableDirty("mcp_enabled") || model.IsVariableDirty("mcp_port"))
	{
		ApplyMcpSetting();
		DirtyMcpStatus();
	}
}

void Automation::Shutdown()
{
	mcpServer.reset();
	scriptEngine.reset();
}

std::string Automation::ServerAddress()
{
	return std::format("http://127.0.0.1:{}/mcp", Settings::mcpPort);
}

bool Automation::EnableServer()
{
	if (Settings::mcpEnabled)
		return false;

	Settings::mcpEnabled = true;
	Settings::Save();

	State::Model().DirtyVariable("mcp_enabled");

	return true;
}
