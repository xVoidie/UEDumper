#include "Apps/Desktop/Windows/LogWindow.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/Interface.hpp"
#include "Apps/Desktop/Platform/Window.hpp"
#include "Apps/Desktop/Settings.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/VirtualList.hpp"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Event.h>

#include <algorithm>
#include <format>

namespace
{
	struct LogLine
	{
		int index = 0;
		Rml::String time;
		Rml::String origin;
		Rml::String message;
		Rml::String level;
	};

	constexpr float logLineHeight = 20.0f;
	constexpr float minimumDockHeight = 96.0f;
	constexpr float maximumDockShare = 0.7f;

	std::vector<LogLine> logLines;
	int logCount = 0;
	Rml::String lastMessage;
	Rml::String lastMessageText;
	Rml::String lastLevel;

	bool dockCollapsed = false;
	float dockHeight = 220.0f;
	Rml::String dockHeightStyle = "220dp";

	bool autoScroll = true;

	int shownRevision = -1;
	VirtualList logList("log", logLineHeight);

	Rml::String LevelName(const LogLevel level)
	{
		switch (level)
		{
		case LogLevel::Debug: return "debug";
		case LogLevel::Warning: return "warning";
		case LogLevel::Error: return "error";
		default: return "info";
		}
	}

	void RefreshVisibleLines()
	{
		const auto first = static_cast<int>(logList.First());
		const auto count = static_cast<int>(logList.Last() - logList.First());

		logLines.clear();

		for (auto& entry : Logger::GetEntries(first, count))
			logLines.push_back({ entry.index, std::move(entry.time), std::move(entry.origin), std::move(entry.message), LevelName(entry.level) });
	}

	void RefreshSummary()
	{
		logCount = Logger::GetEntryCount();
		shownRevision = Logger::GetRevision();

		const auto lastEntry = Logger::GetLastEntry();
		lastMessage = lastEntry.origin + " · " + lastEntry.message;
		lastMessageText = lastEntry.message;
		lastLevel = LevelName(lastEntry.level);
	}

	void SetLogLevel(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList& arguments)
	{
		Settings::showAllLogLevels = !arguments.empty() && arguments[0].Get<bool>();

		Logger::SetLogLevel(Settings::showAllLogLevels ? LogLevel::All : LogLevel::Normal);

		model.DirtyVariable("log_show_all");
	}

	void ExportLogCallback(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	{
		LogWindow::ExportLog();
	}
}

void LogWindow::Bind(Rml::DataModelConstructor& constructor)
{
	if (auto lineHandle = constructor.RegisterStruct<LogLine>())
	{
		lineHandle.RegisterMember("index", &LogLine::index);
		lineHandle.RegisterMember("time", &LogLine::time);
		lineHandle.RegisterMember("origin", &LogLine::origin);
		lineHandle.RegisterMember("message", &LogLine::message);
		lineHandle.RegisterMember("level", &LogLine::level);
	}

	constructor.RegisterArray<std::vector<LogLine>>();

	constructor.Bind("log_entries", &logLines);
	constructor.Bind("log_count", &logCount);
	constructor.Bind("last_message", &lastMessage);
	constructor.Bind("last_message_text", &lastMessageText);
	constructor.Bind("last_level", &lastLevel);
	constructor.Bind("dock_collapsed", &dockCollapsed);
	constructor.Bind("dock_height", &dockHeightStyle);
	constructor.Bind("log_show_all", &Settings::showAllLogLevels);
	constructor.Bind("auto_scroll", &autoScroll);

	logList.Bind(constructor, "log_top", "log_bottom");

	constructor.BindEventCallback("set_log_level", &SetLogLevel);
	constructor.BindEventCallback("export_log", &ExportLogCallback);
}

void LogWindow::ExportLog()
{
	const auto path = Window::GetResourceDirectory().parent_path() / "log.txt";

	if (!Logger::ExportToFile(path))
	{
		Logger::Log(LogLevel::Error, "LOGWINDOW", "Could not write %s", path.string().c_str());
		return;
	}

	Logger::Log(LogLevel::Info, "LOGWINDOW", "Saved log to %s!", path.string().c_str());
	State::ShowToast("Saved log.txt");
}

void LogWindow::Update(Rml::DataModelHandle model)
{
	if ((model.IsVariableDirty("dock_collapsed") || model.IsVariableDirty("auto_scroll")) && autoScroll)
		logList.ScrollToEnd();

	const bool logChanged = Logger::GetRevision() != shownRevision;

	if (logChanged)
	{
		RefreshSummary();

		if (autoScroll)
			logList.ScrollToEnd();

		model.DirtyVariable("log_count");
		model.DirtyVariable("last_message");
		model.DirtyVariable("last_message_text");
		model.DirtyVariable("last_level");
	}

	if (!logList.Update(static_cast<size_t>(logCount)) && !logChanged)
		return;

	RefreshVisibleLines();

	model.DirtyVariable("log_entries");
}

void LogWindow::ResizeDock(Rml::DataModelHandle model, const float mouseY)
{
	const auto* context = Interface::GetContext();

	const float pixelRatio = context->GetDensityIndependentPixelRatio();
	const float contextHeight = static_cast<float>(context->GetDimensions().y) / pixelRatio;

	const float requestedHeight = contextHeight - mouseY / pixelRatio;
	const float maximumHeight = std::max(minimumDockHeight, contextHeight * maximumDockShare);

	dockHeight = std::clamp(requestedHeight, minimumDockHeight, maximumHeight);
	dockHeightStyle = std::format("{}dp", static_cast<int>(dockHeight));

	model.DirtyVariable("dock_height");
}
