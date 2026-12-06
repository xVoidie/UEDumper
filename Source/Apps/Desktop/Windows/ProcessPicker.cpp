#include "Apps/Desktop/Windows/ProcessPicker.hpp"

#include "Core/Base/Platform.hpp"
#include "Core/System/Processes.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/HelloWindow.hpp"

#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <compare>
#include <string_view>

namespace
{
	struct ProcessRow
	{
		Rml::String name;
		int processId = 0;
		int threadCount = 0;
		Rml::String mainThreadName;
	};

	std::vector<Processes::RunningProcess> runningProcesses;
	std::vector<ProcessRow> processRows;
	Rml::String processFilter;
	Rml::String sortColumn = "name";
	bool sortAscending = true;
	bool showThreadNames = UEDUMPER_LINUX;

	std::weak_ordering compareIgnoreCase(const std::string_view left, const std::string_view right)
	{
		return std::lexicographical_compare_three_way(
		    left.begin(), left.end(), right.begin(), right.end(),
		    [](const unsigned char leftCharacter, const unsigned char rightCharacter)
		    { return std::tolower(leftCharacter) <=> std::tolower(rightCharacter); });
	}

	bool containsIgnoreCase(const std::string_view text, const std::string_view part)
	{
		const auto match = std::ranges::search(
		    text, part, [](const unsigned char textCharacter, const unsigned char partCharacter)
		    { return std::tolower(textCharacter) == std::tolower(partCharacter); });

		return !match.empty();
	}

	bool matchesFilter(const Processes::RunningProcess& process, const std::string_view filter)
	{
		if (filter.empty())
			return true;

		return containsIgnoreCase(process.name, filter) || containsIgnoreCase(process.mainThreadName, filter) ||
		       std::to_string(process.processId).starts_with(filter);
	}

	std::weak_ordering compareProcesses(const Processes::RunningProcess& left, const Processes::RunningProcess& right)
	{
		if (sortColumn == "pid")
			return left.processId <=> right.processId;

		if (sortColumn == "threads")
			return left.threadCount <=> right.threadCount;

		if (sortColumn == "thread_name")
			return compareIgnoreCase(left.mainThreadName, right.mainThreadName);

		return compareIgnoreCase(left.name, right.name);
	}

	void refreshRows()
	{
		const auto filter = Rml::StringUtilities::StripWhitespace(processFilter);

		std::ranges::stable_sort(
		    runningProcesses,
		    [](const Processes::RunningProcess& left, const Processes::RunningProcess& right)
		    {
			    const auto ordering = compareProcesses(left, right);

			    return sortAscending ? ordering < 0 : ordering > 0;
		    });

		processRows.clear();

		for (const auto& process : runningProcesses)
		{
			if (matchesFilter(process, filter))
				processRows.push_back({ process.name, static_cast<int>(process.processId), process.threadCount, process.mainThreadName });
		}

		State::dirty("picker_rows");
		State::dirty("picker_count_text");
	}

	void refreshProcesses()
	{
		runningProcesses = Processes::list();

		refreshRows();
	}

	void pickerAction(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList& arguments)
	{
		if (arguments.empty())
			return;

		const auto action = arguments[0].Get<Rml::String>();

		if (action == "open")
		{
			processFilter.clear();
			model.DirtyVariable("picker_filter");

			refreshProcesses();
			State::openDialog("processes");
		}
		else if (action == "refresh")
			refreshProcesses();
		else if (action == "sort" && arguments.size() > 1)
		{
			const auto column = arguments[1].Get<Rml::String>();

			sortAscending = column == sortColumn ? !sortAscending : true;
			sortColumn = column;

			model.DirtyVariable("picker_sort");
			model.DirtyVariable("picker_ascending");

			refreshRows();
		}
		else if (action == "pick" && arguments.size() > 1)
		{
			const int index = arguments[1].Get<int>();
			if (index < 0 || index >= static_cast<int>(processRows.size()))
				return;

			const auto chosenProcess = processRows[static_cast<size_t>(index)];

			State::closeDialog();
			HelloWindow::useProcess(chosenProcess.name, static_cast<uint32_t>(chosenProcess.processId));
		}
	}
}

void ProcessPicker::bind(Rml::DataModelConstructor& constructor)
{
	if (auto handle = constructor.RegisterStruct<ProcessRow>())
	{
		handle.RegisterMember("name", &ProcessRow::name);
		handle.RegisterMember("pid", &ProcessRow::processId);
		handle.RegisterMember("threads", &ProcessRow::threadCount);
		handle.RegisterMember("thread_name", &ProcessRow::mainThreadName);
	}

	constructor.RegisterArray<std::vector<ProcessRow>>();

	constructor.Bind("picker_rows", &processRows);
	constructor.Bind("picker_filter", &processFilter);
	constructor.Bind("picker_sort", &sortColumn);
	constructor.Bind("picker_ascending", &sortAscending);
	constructor.Bind("show_thread_names", &showThreadNames);

	constructor.BindFunc(
	    "picker_count_text", [](Rml::Variant& value)
	    { value = std::to_string(processRows.size()) + " of " + std::to_string(runningProcesses.size()) + " processes"; });

	constructor.BindEventCallback("picker", &pickerAction);
}

void ProcessPicker::update(Rml::DataModelHandle model)
{
	if (model.IsVariableDirty("picker_filter"))
		refreshRows();
}
