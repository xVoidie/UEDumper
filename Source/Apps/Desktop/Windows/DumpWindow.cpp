#include "Apps/Desktop/Windows/DumpWindow.hpp"

#include "Apps/Desktop/Automation.hpp"
#include "Apps/Desktop/Session.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/EditorWindow.hpp"
#include "Apps/Desktop/Workspace.hpp"
#include "Core/Base/Logger.hpp"

#include <RmlUi/Core/Event.h>

#include <array>
#include <chrono>
#include <format>
#include <sstream>
#include <string>

namespace
{
	using Clock = std::chrono::steady_clock;

	struct StageRow
	{
		Rml::String label;
		Rml::String state;
		Rml::String counter;
		Rml::String width;
	};

	constexpr std::array<const char*, 4> stageLabels{
		"Setting up the engine",
		"Checking names",
		"Grouping objects",
		"Generating packages",
	};

	std::vector<StageRow> stageRows;
	Rml::String elapsedText = "00:00";
	Rml::String errorMessage;
	Rml::String failedStageLabel;
	Rml::String problemText;

	bool running = false;
	bool failed = false;
	int failedPhase = 0;
	Clock::time_point startTime;

	void RefreshStages()
	{
		const auto& progress = Session::Progress();
		const int currentPhase = failed ? failedPhase : progress.phase.load();
		const int64_t done = progress.done;
		const int64_t total = progress.total;

		std::vector<StageRow> rows;

		for (int index = 0; index < static_cast<int>(stageLabels.size()); index++)
		{
			StageRow row{ .label = stageLabels[index], .state = "pending", .counter = "Waiting", .width = "0%" };

			if (index < currentPhase)
			{
				row.state = "done";
				row.counter = "Done";
				row.width = "100%";
			}
			else if (index == currentPhase && failed)
			{
				row.state = "failed";
				row.counter = "Failed";
			}
			else if (index == currentPhase)
			{
				row.state = "active";
				row.counter = total > 1 ? Workspace::FormatCount(done) + " / " + Workspace::FormatCount(total) : "Working…";
				row.width = std::format("{}%", total > 0 ? static_cast<int>(std::min<int64_t>(100, done * 100 / total)) : 0);
			}

			rows.push_back(std::move(row));
		}

		const bool changed = rows.size() != stageRows.size() ||
							 !std::ranges::equal(rows, stageRows, [](const StageRow& first, const StageRow& second) { return first.state == second.state && first.counter == second.counter && first.width == second.width; });

		if (!changed)
			return;

		stageRows = std::move(rows);
		State::Dirty("dump_stages");
	}

	void FinishDump(const bool succeeded, const std::string& error)
	{
		running = false;

		if (!succeeded)
		{
			failed = true;
			failedPhase = Session::Progress().phase;
			errorMessage = error;
			failedStageLabel = stageLabels[static_cast<size_t>(failedPhase)];

			Logger::Log(LogLevel::Error, "DUMP", "%s", error.c_str());

			if (const auto* problem = Session::DumpProblem())
			{
				problemText = EngineChecks::Describe(problem->checks);

				std::istringstream lines(problemText);

				for (std::string line; std::getline(lines, line);)
					Logger::Log(LogLevel::Info, "DUMP", "%s", line.c_str());
			}

			RefreshStages();
			State::SetScreen("failed");
			return;
		}

		Session::PublishDump();

		Logger::Log(LogLevel::Info, "DUMP", "Dumped %zu packages in %s", Workspace::Packages().size(), elapsedText.c_str());

		State::offline = false;

		EditorWindow::Reset();
		State::SetScreen("editor");
	}

	void Run(const bool ignoreProblem)
	{
		running = true;
		failed = false;
		failedPhase = 0;
		startTime = Clock::now();
		elapsedText = "00:00";
		errorMessage.clear();
		problemText.clear();

		stageRows.clear();
		RefreshStages();

		State::SetScreen("dumping");

		Session::RunJob([ignoreProblem](DumpProgress& progress, std::string& error) { return Session::CreateEngine(progress, error, ignoreProblem) && Session::GeneratePackages(progress, error); }, &FinishDump);
	}

	void ContinueDump(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& arguments)
	{
		DumpWindow::Continue(!arguments.empty() && arguments[0].Get<Rml::String>() == "ignore");
	}

	void CopyReport(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	{
		const auto* problem = Session::DumpProblem();

		if (problem && State::process)
			State::CopyText(DumpRepair::Report(*State::process, *problem, Session::DumpSetup(), Session::ConfigDirectory()), "Copied the report");
	}

	void CopyPrompt(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	{
		const auto* problem = Session::DumpProblem();
		if (!problem || !State::process)
			return;

		const bool wasOff = Automation::EnableServer();
		const auto prompt = DumpRepair::Prompt(*State::process, *problem, Session::DumpSetup(), Session::ConfigDirectory(), Automation::ServerAddress());

		State::CopyText(prompt, wasOff ? "Copied the prompt and turned on the MCP server" : "Copied the prompt");
	}

	void BackToStart(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	{
		failed = false;
		Session::BeginDump();

		State::SetScreen("start");
	}
}

void DumpWindow::Bind(Rml::DataModelConstructor& constructor)
{
	if (auto stageHandle = constructor.RegisterStruct<StageRow>())
	{
		stageHandle.RegisterMember("label", &StageRow::label);
		stageHandle.RegisterMember("state", &StageRow::state);
		stageHandle.RegisterMember("counter", &StageRow::counter);
		stageHandle.RegisterMember("width", &StageRow::width);
	}

	constructor.RegisterArray<std::vector<StageRow>>();

	constructor.Bind("dump_stages", &stageRows);
	constructor.Bind("dump_elapsed", &elapsedText);
	constructor.Bind("dump_error", &errorMessage);
	constructor.Bind("dump_failed_stage", &failedStageLabel);
	constructor.Bind("dump_problem", &problemText);

	constructor.BindFunc("dump_paused", [](Rml::Variant& value) { value = !Session::IsBusy() && Session::DumpProblem() != nullptr; });

	constructor.BindFunc("dump_can_ignore", [](Rml::Variant& value)
	{
		const auto* problem = Session::IsBusy() ? nullptr : Session::DumpProblem();
		value = problem && problem->canContinueAnyway;
	});

	constructor.BindEventCallback("dump_back", &BackToStart);
	constructor.BindEventCallback("dump_continue", &ContinueDump);
	constructor.BindEventCallback("dump_copy_report", &CopyReport);
	constructor.BindEventCallback("dump_copy_prompt", &CopyPrompt);
}

void DumpWindow::Update()
{
	if (!running)
		return;

	const auto elapsedSeconds = std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - startTime).count();
	auto newElapsedText = std::format("{:02}:{:02}", elapsedSeconds / 60, elapsedSeconds % 60);

	if (newElapsedText != elapsedText)
	{
		elapsedText = std::move(newElapsedText);
		State::Dirty("dump_elapsed");
	}

	RefreshStages();
}

void DumpWindow::Start()
{
	Session::BeginDump();
	Run(false);
}

bool DumpWindow::Continue(const bool ignoreProblem)
{
	if (Session::IsBusy() || !Session::DumpProblem())
		return false;

	Run(ignoreProblem);
	return true;
}
