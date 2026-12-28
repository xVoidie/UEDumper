#include "Mcp/McpServer.hpp"

#include "Core/Base/Logger.hpp"

#include <httplib/httplib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <future>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>

namespace
{
	using Json = nlohmann::json;

	constexpr std::string_view endpointPath = "/mcp";
	constexpr std::string_view latestProtocolVersion = "2025-06-18";
	constexpr std::array supportedProtocolVersions = { "2025-11-25", "2025-06-18", "2025-03-26" };
	constexpr auto toolCallTimeout = std::chrono::seconds(60);

	constexpr int parseErrorCode = -32700;
	constexpr int invalidRequestCode = -32600;
	constexpr int methodNotFoundCode = -32601;
	constexpr int invalidParamsCode = -32602;
	constexpr int internalErrorCode = -32603;

	constexpr const char* serverInstructions = "UEDumper is attached to a running Unreal Engine game. get_process shows the game and its main module, "
											   "list_modules lists loaded modules, read_memory dumps bytes, and run_lua runs Lua against the game. "
											   "Addresses are strings in hex (0x...) or decimal. In Lua, Process.Base() is the main module base, "
											   "Process.ReadU8/U16/U32/U64/I8/I16/I32/I64/Float/Double/Pointer(address) read values, the matching Write "
											   "functions write them, Process.ReadString/ReadWideString(address, maxLength) read text, Hex(value) formats "
											   "a number, and print() output is returned. Lua globals persist between run_lua calls. "
											   "When a dump can't go on, it pauses and the game stays attached. get_dump_status says what is wrong, find_strings, "
											   "disassemble and find_references help to find the cause in the game's code, test_fix tries a decryption script or offsets "
											   "on the live game without changing anything, and apply_fix saves the fix and continues the dump.";

	struct PendingCall
	{
		Json request;
		std::promise<Json> response;
	};

	Json ErrorResponse(const Json& id, const int code, const std::string& message)
	{
		return { { "jsonrpc", "2.0" }, { "id", id }, { "error", { { "code", code }, { "message", message } } } };
	}

	Json ResultResponse(const Json& id, Json result)
	{
		return { { "jsonrpc", "2.0" }, { "id", id }, { "result", std::move(result) } };
	}

	bool IsLocalOrigin(const std::string& origin)
	{
		const size_t schemeEnd = origin.find("://");
		if (schemeEnd == std::string::npos)
			return false;

		const auto authority = std::string_view(origin).substr(schemeEnd + 3);
		const auto host = authority.starts_with('[') ? authority.substr(0, authority.find(']') + 1) : authority.substr(0, authority.find(':'));

		return host == "localhost" || host == "127.0.0.1" || host == "[::1]";
	}

	std::string NegotiatedProtocolVersion(const Json& params)
	{
		const auto requested = params.value("protocolVersion", std::string());

		for (const char* supported : supportedProtocolVersions)
		{
			if (requested == supported)
				return requested;
		}

		return std::string(latestProtocolVersion);
	}
}

struct McpServer::Implementation
{
	std::vector<McpTool> tools;
	std::function<void()> wake;

	std::unique_ptr<httplib::Server> server;
	std::thread serverThread;
	uint16_t port = 0;

	std::mutex queueMutex;
	bool acceptingCalls = false;
	std::deque<std::shared_ptr<PendingCall>> pendingCalls;

	Json ToolList() const
	{
		Json toolList = Json::array();

		for (const auto& tool : tools)
		{
			toolList.push_back({ { "name", tool.name }, { "description", tool.description }, { "inputSchema", tool.inputSchema } });
		}

		return { { "tools", std::move(toolList) } };
	}

	Json QueueToolCall(const Json& request)
	{
		auto pendingCall = std::make_shared<PendingCall>();
		pendingCall->request = request;

		auto response = pendingCall->response.get_future();

		{
			const std::scoped_lock lock(queueMutex);

			if (!acceptingCalls)
				return ErrorResponse(request["id"], internalErrorCode, "the MCP server is shutting down");

			pendingCalls.push_back(pendingCall);
		}

		if (wake)
			wake();

		if (response.wait_for(toolCallTimeout) != std::future_status::ready)
			return ErrorResponse(request["id"], internalErrorCode, "UEDumper didn't answer in time");

		return response.get();
	}

	Json CallTool(const Json& request) const
	{
		const auto& id = request["id"];
		const auto params = request.value("params", Json::object());
		const auto toolName = params.value("name", std::string());

		const auto tool = std::ranges::find(tools, toolName, &McpTool::name);
		if (tool == tools.end())
			return ErrorResponse(id, invalidParamsCode, "unknown tool " + toolName);

		const auto arguments = params.value("arguments", Json::object());

		McpToolResult result;

		try
		{
			result = tool->handler(arguments);
		}
		catch (const std::exception& exception)
		{
			result = { exception.what(), true };
		}

		return ResultResponse(id, { { "content", Json::array({ { { "type", "text" }, { "text", result.text } } }) }, { "isError", result.isError } });
	}

	std::optional<Json> HandleMessage(const Json& message)
	{
		if (!message.is_object() || message.value("jsonrpc", std::string()) != "2.0")
			return ErrorResponse(nullptr, invalidRequestCode, "expected a JSON-RPC 2.0 message");

		if (!message.contains("method") || !message.contains("id"))
			return std::nullopt;

		if (!message["method"].is_string())
			return ErrorResponse(message["id"], invalidRequestCode, "method has to be a string");

		const auto& id = message["id"];
		const auto method = message["method"].get<std::string>();
		const auto params = message.value("params", Json::object());

		if (!params.is_object())
			return ErrorResponse(id, invalidParamsCode, "params has to be an object");

		if (method == "initialize")
		{
			return ResultResponse(id, {
										  { "protocolVersion", NegotiatedProtocolVersion(params) },
										  { "capabilities", { { "tools", { { "listChanged", false } } } } },
										  { "serverInfo", { { "name", "UEDumper" }, { "version", UEDUMPER_VERSION } } },
										  { "instructions", serverInstructions },
									  });
		}

		if (method == "ping")
			return ResultResponse(id, Json::object());

		if (method == "tools/list")
			return ResultResponse(id, ToolList());

		if (method == "tools/call")
		{
			const bool hasToolName = params.contains("name") && params["name"].is_string();
			const bool hasValidArguments = !params.contains("arguments") || params["arguments"].is_object();

			if (!hasToolName || !hasValidArguments)
				return ErrorResponse(id, invalidParamsCode, "tools/call needs a tool name and an arguments object");

			return QueueToolCall(message);
		}

		return ErrorResponse(id, methodNotFoundCode, "unknown method " + method);
	}

	void HandlePost(const httplib::Request& request, httplib::Response& response)
	{
		if (request.has_header("Origin") && !IsLocalOrigin(request.get_header_value("Origin")))
		{
			response.status = 403;
			return;
		}

		const auto message = Json::parse(request.body, nullptr, false);

		if (message.is_discarded())
		{
			response.status = 400;
			response.set_content(ErrorResponse(nullptr, parseErrorCode, "the body isn't valid JSON").dump(), "application/json");
			return;
		}

		std::optional<Json> reply;

		try
		{
			reply = HandleMessage(message);
		}
		catch (const Json::exception& exception)
		{
			reply = ErrorResponse(nullptr, invalidRequestCode, exception.what());
		}

		if (!reply)
		{
			response.status = 202;
			return;
		}

		response.set_content(reply->dump(-1, ' ', false, Json::error_handler_t::replace), "application/json");
	}

	void FailPendingCalls()
	{
		const std::scoped_lock lock(queueMutex);

		acceptingCalls = false;

		for (const auto& pendingCall : pendingCalls)
			pendingCall->response.set_value(ErrorResponse(pendingCall->request["id"], internalErrorCode, "the MCP server stopped"));

		pendingCalls.clear();
	}
};

McpServer::McpServer() : implementation(std::make_unique<Implementation>()) {}

McpServer::~McpServer()
{
	Stop();
}

void McpServer::AddTool(McpTool tool)
{
	implementation->tools.push_back(std::move(tool));
}

void McpServer::SetWakeCallback(std::function<void()> callback)
{
	implementation->wake = std::move(callback);
}

bool McpServer::Start(const uint16_t port)
{
	Stop();

	auto server = std::make_unique<httplib::Server>();
	const std::string path(endpointPath);

	server->Post(path, [this](const httplib::Request& request, httplib::Response& response) { implementation->HandlePost(request, response); });

	server->Get(path, [](const httplib::Request&, httplib::Response& response) { response.status = 405; });
	server->Delete(path, [](const httplib::Request&, httplib::Response& response) { response.status = 405; });

	if (!server->bind_to_port("127.0.0.1", port))
	{
		Logger::Log(LogLevel::Error, "MCP", "Couldn't listen on 127.0.0.1:%u. Another program may be using the port.", port);
		return false;
	}

	{
		const std::scoped_lock lock(implementation->queueMutex);
		implementation->acceptingCalls = true;
	}

	implementation->server = std::move(server);
	implementation->port = port;
	implementation->serverThread = std::thread([server = implementation->server.get()] { server->listen_after_bind(); });

	Logger::Log(LogLevel::Info, "MCP", "Listening on http://127.0.0.1:%u%s", port, std::string(endpointPath).c_str());
	return true;
}

void McpServer::Stop()
{
	if (!implementation->server)
		return;

	implementation->FailPendingCalls();

	implementation->server->stop();

	if (implementation->serverThread.joinable())
		implementation->serverThread.join();

	implementation->server.reset();
	implementation->port = 0;

	Logger::Log(LogLevel::Info, "MCP", "Stopped the MCP server");
}

bool McpServer::IsRunning() const
{
	return implementation->server != nullptr;
}

uint16_t McpServer::Port() const
{
	return implementation->port;
}

void McpServer::Poll()
{
	std::deque<std::shared_ptr<PendingCall>> calls;

	{
		const std::scoped_lock lock(implementation->queueMutex);
		calls.swap(implementation->pendingCalls);
	}

	for (const auto& call : calls)
		call->response.set_value(implementation->CallTool(call->request));
}
