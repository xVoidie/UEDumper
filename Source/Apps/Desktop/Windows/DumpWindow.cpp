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

	void logDumpLines(const size_t untilLine)
	{
		const auto& sampleLog = SampleData::log();

		while (firstDumpLogLine + logCursor < std::min(untilLine + firstDumpLogLine, sampleLog.size()))
		{
			const auto& seed = sampleLog[firstDumpLogLine + logCursor];
			Logger::log(seed.level, seed.origin, "%s", seed.message.c_str());

			logCursor++;
		}
	}

	size_t dumpLogLength()
	{
		return SampleData::log().size() - firstDumpLogLine;
	}

	void refreshStages()
	{
		const auto& stages = SampleData::dumpStages();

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
				row.counter = SampleData::formatCount(done) + " / " + SampleData::formatCount(stage.total);

			row.width = std::format("{}%", std::min(100, done * 100 / std::max(1, stage.total)));

			stageRows.push_back(std::move(row));
		}

		State::dirty("dump_stages");
	}

	void tick()
	{
		const auto& stages = SampleData::dumpStages();

		tickCount++;

		if (tickCount < warmupTicks)
		{
			logDumpLines(std::min<size_t>(logCursor + 1, warmupLogLines));
			return;
		}

		const int stageTotal = stages[stageIndex].total;

		stageDone = std::min(stageTotal, stageDone + static_cast<int>(std::ceil(stageTotal / static_cast<double>(ticksPerStage))));

		if (stageDone >= stageTotal)
		{
			stageIndex++;
			stageDone = 0;

			const auto logLimit = static_cast<size_t>(std::round(static_cast<double>(dumpLogLength()) * static_cast<double>(stageIndex + 1) / static_cast<double>(stages.size() + 1)));

			logDumpLines(std::min(dumpLogLength(), logLimit));
		}

		if (stageIndex >= stages.size())
		{
			logDumpLines(dumpLogLength());

			running = false;
			State::offline = false;

			EditorWindow::reset();
			State::setScreen("editor");
			return;
		}

		refreshStages();
	}

	void exitApplication(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	{
		State::showToast("UEDumper would close here");
	}
}

void DumpWindow::bind(Rml::DataModelConstructor& constructor)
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

	constructor.BindEventCallback("exit_application", &exitApplication);
}

void DumpWindow::update()
{
	if (!running)
		return;

	const auto now = Clock::now();
	const auto elapsedSeconds = std::chrono::duration_cast<std::chrono::seconds>(now - startTime).count();
	auto newElapsedText = std::format("{:02}:{:02}", elapsedSeconds / 60, elapsedSeconds % 60);

	if (newElapsedText != elapsedText)
	{
		elapsedText = std::move(newElapsedText);
		State::dirty("dump_elapsed");
	}

	while (running && now >= nextTickTime)
	{
		nextTickTime += tickInterval;
		tick();
	}
}

void DumpWindow::start()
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

	refreshStages();

	State::setScreen("dumping");
}

void DumpWindow::fail()
{
	const auto& sampleLog = SampleData::log();

	running = false;
	failed = true;
	stageIndex = failedStageIndex;
	stageDone = 0;

	for (size_t index = firstDumpLogLine; index < 20 && index < sampleLog.size(); index++)
		Logger::log(sampleLog[index].level, sampleLog[index].origin, "%s", sampleLog[index].message.c_str());

	errorMessage = "Memory corruption avoided! FName nameLength > NAME_SIZE! Setting WITH_CASE_PRESERVING_NAME=TRUE might resolve this issue";
	failedStageLabel = SampleData::dumpStages()[failedStageIndex].label;

	Logger::log(LogLevel::Error, "CORE", "%s", errorMessage.c_str());
	Logger::log(LogLevel::Error, "DUMPPROGRESS", "No success at caching FNames!");

	refreshStages();

	State::setScreen("failed");
}
