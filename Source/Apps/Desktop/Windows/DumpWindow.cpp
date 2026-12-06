#include "Apps/Desktop/Windows/DumpWindow.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/SampleData.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/EditorWindow.hpp"

#include <RmlUi/Core/Event.h>

#include <chrono>
#include <cmath>
#include <format>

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

	constexpr auto tickInterval = std::chrono::milliseconds(60);
	constexpr int warmupTicks = 6;
	constexpr int warmupLogLines = 3;
	constexpr int ticksPerStage = 22;
	constexpr size_t firstDumpLogLine = 7;
	constexpr int failedStageIndex = 2;

	std::vector<StageRow> stageRows;
	Rml::String elapsedText = "00:00";
	Rml::String errorMessage;
	Rml::String failedStageLabel;

	bool running = false;
	bool failed = false;
	size_t stageIndex = 0;
	int stageDone = 0;
	int tickCount = 0;
	size_t logCursor = 0;
	Clock::time_point startTime;
	Clock::time_point nextTickTime;

	void LogDumpLines(const size_t untilLine)
	{
		const auto& sampleLog = SampleData::Log();

		while (firstDumpLogLine + logCursor < std::min(untilLine + firstDumpLogLine, sampleLog.size()))
		{
			const auto& seed = sampleLog[firstDumpLogLine + logCursor];
			Logger::Log(seed.level, seed.origin, "%s", seed.message.c_str());

			logCursor++;
		}
	}

	size_t DumpLogLength()
	{
		return SampleData::Log().size() - firstDumpLogLine;
	}

	void RefreshStages()
	{
		const auto& stages = SampleData::DumpStages();

		stageRows.clear();

		for (size_t index = 0; index < stages.size(); index++)
		{
			const auto& stage = stages[index];
			StageRow row{ .label = stage.label, .state = "pending", .counter = "Waiting", .width = "0%" };

			if (index < stageIndex)
				row.state = "done";

			if (index == stageIndex)
				row.state = failed ? "failed" : "active";

			const int done = index == stageIndex ? stageDone : row.state == "done" ? stage.total
			                                                                       : 0;

			if (row.state == "failed")
				row.counter = "Failed";
			else if (row.state == "active" && index == 0 && done == 0)
				row.counter = "Initializing…";
			else if (row.state != "pending")
				row.counter = SampleData::FormatCount(done) + " / " + SampleData::FormatCount(stage.total);

			row.width = std::format("{}%", std::min(100, done * 100 / std::max(1, stage.total)));

			stageRows.push_back(std::move(row));
		}

		State::Dirty("dump_stages");
	}

	void Tick()
	{
		const auto& stages = SampleData::DumpStages();

		tickCount++;

		if (tickCount < warmupTicks)
		{
			LogDumpLines(std::min<size_t>(logCursor + 1, warmupLogLines));
			return;
		}

		const int stageTotal = stages[stageIndex].total;

		stageDone = std::min(stageTotal, stageDone + static_cast<int>(std::ceil(stageTotal / static_cast<double>(ticksPerStage))));

		if (stageDone >= stageTotal)
		{
			stageIndex++;
			stageDone = 0;

			const auto logLimit = static_cast<size_t>(std::round(static_cast<double>(DumpLogLength()) * static_cast<double>(stageIndex + 1) / static_cast<double>(stages.size() + 1)));

			LogDumpLines(std::min(DumpLogLength(), logLimit));
		}

		if (stageIndex >= stages.size())
		{
			LogDumpLines(DumpLogLength());

			running = false;
			State::offline = false;

			EditorWindow::Reset();
			State::SetScreen("editor");
			return;
		}

		RefreshStages();
	}

	void ExitApplication(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	{
		State::ShowToast("UEDumper would close here");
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

	constructor.BindEventCallback("exit_application", &ExitApplication);
}

void DumpWindow::Update()
{
	if (!running)
		return;

	const auto now = Clock::now();
	const auto elapsedSeconds = std::chrono::duration_cast<std::chrono::seconds>(now - startTime).count();
	auto newElapsedText = std::format("{:02}:{:02}", elapsedSeconds / 60, elapsedSeconds % 60);

	if (newElapsedText != elapsedText)
	{
		elapsedText = std::move(newElapsedText);
		State::Dirty("dump_elapsed");
	}

	while (running && now >= nextTickTime)
	{
		nextTickTime += tickInterval;
		Tick();
	}
}

void DumpWindow::Start()
{
	running = true;
	failed = false;
	stageIndex = 0;
	stageDone = 0;
	tickCount = 0;
	logCursor = 0;
	startTime = Clock::now();
	nextTickTime = startTime + tickInterval;
	elapsedText = "00:00";

	RefreshStages();

	State::SetScreen("dumping");
}

void DumpWindow::Fail()
{
	const auto& sampleLog = SampleData::Log();

	running = false;
	failed = true;
	stageIndex = failedStageIndex;
	stageDone = 0;

	for (size_t index = firstDumpLogLine; index < 20 && index < sampleLog.size(); index++)
		Logger::Log(sampleLog[index].level, sampleLog[index].origin, "%s", sampleLog[index].message.c_str());

	errorMessage = "Memory corruption avoided! FName nameLength > NAME_SIZE! Setting WITH_CASE_PRESERVING_NAME=TRUE might resolve this issue";
	failedStageLabel = SampleData::DumpStages()[failedStageIndex].label;

	Logger::Log(LogLevel::Error, "CORE", "%s", errorMessage.c_str());
	Logger::Log(LogLevel::Error, "DUMPPROGRESS", "No success at caching FNames!");

	RefreshStages();

	State::SetScreen("failed");
}
