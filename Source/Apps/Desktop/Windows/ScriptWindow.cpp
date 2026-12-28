#include "Apps/Desktop/Windows/ScriptWindow.hpp"

#include "Apps/Desktop/Interface.hpp"
#include "Apps/Desktop/LuaText.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/UiFiles.hpp"
#include "Apps/Desktop/VirtualList.hpp"
#include "Apps/Desktop/Platform/Window.hpp"
#include "Apps/Desktop/Windows/WindowHelpers.hpp"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlTextArea.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/StringUtilities.h>
#include <RmlUi/Core/SystemInterface.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace
{
	using Clock = std::chrono::steady_clock;

	constexpr const char* editorId = "script-editor";
	constexpr const char* folderName = "Scripts";
	constexpr const char* extension = ".lua";
	constexpr const char* indentText = "    ";
	constexpr std::string_view invalidNameCharacters = "/\\:*?\"<>|";
	constexpr size_t indentWidth = 4;
	constexpr float lineHeight = 20.0f;
	constexpr size_t maximumOutputLines = 5000;
	constexpr size_t maximumHistory = 200;
	constexpr auto historyInterval = std::chrono::milliseconds(700);
	constexpr auto fileCheckInterval = std::chrono::seconds(1);

	constexpr const char* starterScript = "local world = GetWorld()\n"
										  "\n"
										  "if world then\n"
										  "    print(world:GetPathName())\n"
										  "else\n"
										  "    print(\"No world is loaded\")\n"
										  "end\n";

	struct Snapshot
	{
		std::string text;
		int cursor = 0;
	};

	struct Document
	{
		std::string name;
		std::string text;
		std::string savedText;
		bool usesTabs = false;
		std::filesystem::file_time_type fileTime;
		int cursor = 0;
		int errorLine = 0;
		std::vector<Snapshot> undo;
		std::vector<Snapshot> redo;
		Clock::time_point lastEdit;
	};

	struct FileRow
	{
		Rml::String name;
		bool isExample = false;
		bool isSelected = false;
		bool isModified = false;

		bool operator==(const FileRow& other) const = default;
	};

	struct LineRow
	{
		int number = 0;
		std::vector<LuaText::Token> tokens;
		bool hasError = false;
	};

	struct OutputRow
	{
		Rml::String text;
		bool isError = false;
	};

	struct ScriptRun
	{
		std::unique_ptr<ScriptEngine> engine;
		std::jthread worker;
		Clock::time_point startTime;
		std::string name;
		std::mutex mutex;
		std::deque<std::string> pendingLines;
		std::string partialLine;
		size_t droppedLines = 0;
		std::optional<ScriptResult> result;
	};

	ScriptWindow::Handlers handlers;

	std::vector<Document> documents;
	std::vector<std::string> fileNames;
	std::string selectedName;
	Rml::String previousScreen = "editor";

	std::vector<FileRow> fileRows;
	std::vector<LineRow> lineRows;
	std::vector<std::vector<LuaText::Token>> highlightedLines;
	Rml::String linesTop = "0px";
	Rml::String linesLeft = "0px";
	size_t firstLine = 0;
	size_t visibleLines = 0;
	bool linesChanged = true;

	std::vector<OutputRow> output;
	std::vector<OutputRow> outputRows;
	VirtualList outputList("script-output", 18.0f);
	bool outputChanged = false;

	Rml::String nameDraft;
	Rml::String statusText;
	bool deleteArmed = false;
	bool stopping = false;
	std::optional<int> pendingCursor;
	Clock::time_point nextFileCheck;

	std::unique_ptr<ScriptRun> scriptRun;

	std::filesystem::path Folder()
	{
		return Window::GetBaseDirectory() / folderName;
	}

	std::filesystem::path PathOf(const std::string& name)
	{
		return Folder() / (name + extension);
	}

	Document* FindDocument(const std::string& name)
	{
		const auto found = std::ranges::find(documents, name, &Document::name);

		return found != documents.end() ? &*found : nullptr;
	}

	Document* CurrentDocument()
	{
		return FindDocument(selectedName);
	}

	Rml::ElementFormControlTextArea* EditorElement()
	{
		auto* document = Interface::GetDocument();

		return document ? dynamic_cast<Rml::ElementFormControlTextArea*>(document->GetElementById(editorId)) : nullptr;
	}

	bool IsEditorFocused()
	{
		const auto* editor = EditorElement();

		return editor && Interface::GetContext()->GetFocusElement() == editor;
	}

	std::string WithSpaces(const std::string_view source)
	{
		std::string text;

		for (const char character : source)
		{
			if (character == '\t')
				text += indentText;
			else if (character != '\r')
				text += character;
		}

		return text;
	}

	std::string WithTabs(const std::string_view source)
	{
		std::string text;
		size_t position = 0;

		while (position < source.size())
		{
			while (source.substr(position, indentWidth) == indentText)
			{
				text += '\t';
				position += indentWidth;
			}

			const size_t lineEnd = source.find('\n', position);
			const size_t next = lineEnd == std::string_view::npos ? source.size() : lineEnd + 1;

			text += source.substr(position, next - position);
			position = next;
		}

		return text;
	}

	std::optional<std::string> ReadFile(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
			return std::nullopt;

		return std::string(std::istreambuf_iterator<char>(file), {});
	}

	void SetText(Document& document, const std::string_view source)
	{
		document.usesTabs = source.contains('\t');
		document.text = WithSpaces(source);
		document.savedText = document.text;
	}

	bool Save(Document& document)
	{
		const auto path = PathOf(document.name);

		std::error_code errorCode;
		std::filesystem::create_directories(path.parent_path(), errorCode);

		std::ofstream file(path, std::ios::binary);
		file << (document.usesTabs ? WithTabs(document.text) : document.text);
		file.close();

		if (!file)
		{
			State::ShowToast("Couldn't write " + State::DisplayPath(path));
			return false;
		}

		document.savedText = document.text;
		document.fileTime = std::filesystem::last_write_time(path, errorCode);

		return true;
	}

	void ScanFiles()
	{
		fileNames.clear();

		std::error_code errorCode;

		for (const auto& entry : std::filesystem::directory_iterator(Folder(), errorCode))
		{
			if (entry.is_regular_file(errorCode) && entry.path().extension() == extension)
				fileNames.push_back(entry.path().stem().string());
		}

		std::ranges::sort(fileNames);
	}

	void RefreshFiles()
	{
		std::vector<FileRow> rows;

		const auto addRow = [&rows](const std::string& name, const bool isExample)
		{
			const auto* document = isExample ? nullptr : FindDocument(name);
			const bool isModified = document && document->text != document->savedText;

			rows.push_back({ name, isExample, !isExample && name == selectedName, isModified });
		};

		auto names = fileNames;

		for (const auto& document : documents)
		{
			if (!std::ranges::contains(names, document.name))
				names.push_back(document.name);
		}

		std::ranges::sort(names);

		for (const auto& name : names)
			addRow(name, false);

		for (const auto& file : UiFiles::Files())
		{
			if (!file.path.contains('/') && file.path.ends_with(extension))
				addRow(std::filesystem::path(file.path).stem().string(), true);
		}

		if (rows == fileRows)
			return;

		fileRows = std::move(rows);
		State::Dirty("script_files");
	}

	void ShowDocument()
	{
		auto* document = CurrentDocument();
		auto* editor = EditorElement();

		if (!document || !editor)
			return;

		editor->SetValue(document->text);
		pendingCursor = document->cursor;

		highlightedLines = LuaText::Highlight(document->text);
		linesChanged = true;

		nameDraft = document->name;
		deleteArmed = false;

		State::Dirty("script_name");
		State::Dirty("script_delete_armed");

		RefreshFiles();
	}

	void SaveIfChanged()
	{
		auto* document = CurrentDocument();

		if (document && document->text != document->savedText)
			Save(*document);
	}

	void SelectScript(const std::string& name)
	{
		SaveIfChanged();

		if (!FindDocument(name))
		{
			const auto source = ReadFile(PathOf(name));

			if (!source)
			{
				State::ShowToast("Couldn't read " + State::DisplayPath(PathOf(name)));
				ScanFiles();
				RefreshFiles();
				return;
			}

			Document document{ .name = name };
			SetText(document, *source);

			std::error_code errorCode;
			document.fileTime = std::filesystem::last_write_time(PathOf(name), errorCode);

			documents.push_back(std::move(document));
		}

		selectedName = name;
		ScanFiles();
		ShowDocument();
	}

	std::string UnusedName(const std::string& wantedName)
	{
		const auto isUsed = [](const std::string& name) { return FindDocument(name) || std::filesystem::exists(PathOf(name)); };

		auto name = wantedName;

		for (int number = 2; isUsed(name); number++)
			name = std::format("{} {}", wantedName, number);

		return name;
	}

	void CreateScript(const std::string& wantedName, const std::string_view source)
	{
		SaveIfChanged();

		Document document{ .name = UnusedName(wantedName) };
		SetText(document, source);

		selectedName = document.name;
		documents.push_back(std::move(document));

		ShowDocument();
	}

	void OpenExample(const std::string& name)
	{
		const auto* file = UiFiles::Find(name + extension);
		if (!file)
			return;

		const auto* existing = FindDocument(name);

		if (existing || std::filesystem::exists(PathOf(name)))
			SelectScript(name);
		else
			CreateScript(name, file->contents);
	}

	void RenameScript()
	{
		auto* document = CurrentDocument();
		if (!document)
			return;

		auto name = Rml::StringUtilities::StripWhitespace(nameDraft);

		if (name.ends_with(extension))
			name.resize(name.size() - std::string_view(extension).size());

		if (name == document->name)
			return;

		const bool isValid = !name.empty() && !name.starts_with('.') && name.find_first_of(invalidNameCharacters) == std::string::npos;

		if (!isValid || FindDocument(name) || std::filesystem::exists(PathOf(name)))
		{
			State::ShowToast(isValid ? name + " already exists" : "Use a valid file name");
			nameDraft = document->name;
			State::Dirty("script_name");
			return;
		}

		std::error_code errorCode;

		if (std::filesystem::exists(PathOf(document->name)))
			std::filesystem::rename(PathOf(document->name), PathOf(name), errorCode);

		if (errorCode)
		{
			State::ShowToast("Couldn't rename the script: " + errorCode.message());
			return;
		}

		document->name = name;
		selectedName = name;
		nameDraft = name;

		State::Dirty("script_name");

		ScanFiles();
		RefreshFiles();
	}

	void DeleteScript()
	{
		if (!deleteArmed)
		{
			deleteArmed = true;
			State::Dirty("script_delete_armed");
			return;
		}

		const auto name = selectedName;
		std::error_code errorCode;
		std::filesystem::remove(PathOf(name), errorCode);

		if (errorCode)
		{
			State::ShowToast("Couldn't delete the script: " + errorCode.message());
			return;
		}

		std::erase_if(documents, [&name](const Document& document) { return document.name == name; });
		selectedName.clear();

		ScanFiles();

		if (!fileNames.empty())
			SelectScript(fileNames.front());
		else if (!documents.empty())
			SelectScript(documents.front().name);
		else
			CreateScript("Script", starterScript);
	}

	int LineAt(const std::string& text, const int cursor)
	{
		const auto end = text.begin() + std::min<ptrdiff_t>(Rml::StringUtilities::ConvertCharacterOffsetToByteOffset(text, cursor), static_cast<ptrdiff_t>(text.size()));

		return static_cast<int>(std::count(text.begin(), end, '\n'));
	}

	void Replace(Document& document, std::string text, const int selectionStart, const int selectionEnd)
	{
		auto* editor = EditorElement();
		if (!editor)
			return;

		editor->SetValue(text);
		editor->SetSelectionRange(selectionStart, selectionEnd);

		document.undo.push_back({ std::move(document.text), document.cursor });
		document.redo.clear();
		document.text = std::move(text);
		document.cursor = selectionEnd;
		document.lastEdit = {};
		document.errorLine = 0;

		highlightedLines = LuaText::Highlight(document.text);
		linesChanged = true;
	}

	void InsertText(Document& document, const std::string& inserted)
	{
		int selectionStart = 0;
		int selectionEnd = 0;
		EditorElement()->GetSelection(&selectionStart, &selectionEnd, nullptr);

		auto text = document.text;
		const auto first = static_cast<size_t>(Rml::StringUtilities::ConvertCharacterOffsetToByteOffset(text, selectionStart));
		const auto last = static_cast<size_t>(Rml::StringUtilities::ConvertCharacterOffsetToByteOffset(text, selectionEnd));

		text.replace(first, last - first, inserted);

		const int cursor = selectionStart + static_cast<int>(Rml::StringUtilities::LengthUTF8(inserted));
		Replace(document, std::move(text), cursor, cursor);
	}

	std::string IndentFor(const std::string& text, const size_t lineEnd)
	{
		const size_t previousBreak = lineEnd == 0 ? std::string::npos : text.rfind('\n', lineEnd - 1);
		const size_t lineStart = previousBreak == std::string::npos ? 0 : previousBreak + 1;
		const auto line = Rml::StringUtilities::StripWhitespace(text.substr(lineStart, lineEnd - lineStart));

		auto indent = text.substr(lineStart, std::min(text.find_first_not_of(' ', lineStart), lineEnd) - lineStart);

		const auto endsWithWord = [&line](const std::string_view word) { return line.ends_with(word) && (line.size() == word.size() || !std::isalnum(static_cast<unsigned char>(line[line.size() - word.size() - 1]))); };

		const bool opensFunction = line.contains("function") && line.ends_with(')') && !line.starts_with("--");
		const bool opensBlock = opensFunction || line.ends_with('{') || endsWithWord("then") || endsWithWord("do") || endsWithWord("else") || endsWithWord("repeat");

		if (opensBlock)
			indent += indentText;

		return indent;
	}

	template <typename Change>
	void ChangeLines(Document& document, const Change& change)
	{
		int selectionStart = 0;
		int selectionEnd = 0;
		EditorElement()->GetSelection(&selectionStart, &selectionEnd, nullptr);

		const int firstChanged = LineAt(document.text, selectionStart);
		const int lastChanged = LineAt(document.text, selectionEnd > selectionStart ? selectionEnd - 1 : selectionEnd);

		std::vector<std::string> changedLines;
		size_t position = 0;

		for (size_t lineStart = 0; lineStart <= document.text.size(); lineStart = position + 1)
		{
			position = std::min(document.text.find('\n', lineStart), document.text.size());
			changedLines.push_back(document.text.substr(lineStart, position - lineStart));
		}

		change(std::span(changedLines).subspan(static_cast<size_t>(firstChanged), static_cast<size_t>(lastChanged - firstChanged + 1)));

		std::string text;
		int rangeStart = 0;
		int rangeEnd = 0;

		for (size_t index = 0; index < changedLines.size(); index++)
		{
			if (index > 0)
				text += '\n';

			if (static_cast<int>(index) == firstChanged)
				rangeStart = static_cast<int>(Rml::StringUtilities::LengthUTF8(text));

			text += changedLines[index];

			if (static_cast<int>(index) == lastChanged)
				rangeEnd = static_cast<int>(Rml::StringUtilities::LengthUTF8(text));
		}

		if (text == document.text)
			return;

		const bool hasSelection = selectionEnd > selectionStart;
		const int lengthChange = static_cast<int>(Rml::StringUtilities::LengthUTF8(text)) - static_cast<int>(Rml::StringUtilities::LengthUTF8(document.text));
		const int cursor = std::max(rangeStart, selectionEnd + lengthChange);

		Replace(document, std::move(text), hasSelection ? rangeStart : cursor, hasSelection ? rangeEnd : cursor);
	}

	void Unindent(Document& document)
	{
		ChangeLines(document, [](const std::span<std::string> lines)
		{
			for (auto& line : lines)
				line.erase(0, std::min({ line.find_first_not_of(' '), line.size(), indentWidth }));
		});
	}

	void IndentLines(Document& document)
	{
		ChangeLines(document, [](const std::span<std::string> lines)
		{
			for (auto& line : lines)
			{
				if (!line.empty())
					line.insert(0, indentText);
			}
		});
	}

	void ToggleComment(Document& document)
	{
		ChangeLines(document, [](const std::span<std::string> lines)
		{
			const auto isBlank = [](const std::string& line) { return line.find_first_not_of(' ') == std::string::npos; };
			const auto isCommented = [&](const std::string& line) { return isBlank(line) || line.compare(line.find_first_not_of(' '), 2, "--") == 0; };

			const bool removes = std::ranges::all_of(lines, isCommented);

			for (auto& line : lines)
			{
				if (isBlank(line))
					continue;

				const size_t start = line.find_first_not_of(' ');

				if (removes)
					line.erase(start, line.compare(start, 3, "-- ") == 0 ? 3 : 2);
				else
					line.insert(start, "-- ");
			}
		});
	}

	void ReadEditor()
	{
		auto* document = CurrentDocument();
		auto* editor = EditorElement();

		if (!document || !editor)
			return;

		int cursor = 0;
		editor->GetSelection(nullptr, &cursor, nullptr);

		auto text = editor->GetValue();

		if (text == document->text)
		{
			if (IsEditorFocused())
				document->cursor = cursor;

			return;
		}

		const auto now = Clock::now();
		const bool joinsLastEdit = now - document->lastEdit < historyInterval && !document->undo.empty();

		const auto cursorByte = static_cast<size_t>(Rml::StringUtilities::ConvertCharacterOffsetToByteOffset(text, cursor));
		const bool addedLine = text.size() == document->text.size() + 1 && cursorByte > 0 && text[cursorByte - 1] == '\n';

		if (addedLine)
		{
			const auto indent = IndentFor(text, cursorByte - 1);

			if (!indent.empty())
			{
				text.insert(cursorByte, indent);
				cursor += static_cast<int>(indent.size());

				editor->SetValue(text);
				editor->SetSelectionRange(cursor, cursor);
			}
		}

		if (!joinsLastEdit)
			document->undo.push_back({ document->text, document->cursor });

		if (document->undo.size() > maximumHistory)
			document->undo.erase(document->undo.begin());

		document->redo.clear();
		document->text = std::move(text);
		document->cursor = cursor;
		document->lastEdit = now;
		document->errorLine = 0;

		highlightedLines = LuaText::Highlight(document->text);
		linesChanged = true;

		RefreshFiles();
	}

	void StepHistory(Document& document, std::vector<Snapshot>& from, std::vector<Snapshot>& to)
	{
		if (from.empty())
			return;

		to.push_back({ std::move(document.text), document.cursor });

		auto snapshot = std::move(from.back());
		from.pop_back();

		document.text = std::move(snapshot.text);
		document.cursor = snapshot.cursor;
		document.lastEdit = {};

		ShowDocument();
	}

	void JumpToLine(const int line)
	{
		const auto* document = CurrentDocument();
		if (!document || line <= 0)
			return;

		size_t position = 0;

		for (int current = 1; current < line; current++)
		{
			const size_t next = document->text.find('\n', position);
			if (next == std::string::npos)
				break;

			position = next + 1;
		}

		pendingCursor = Rml::StringUtilities::ConvertByteOffsetToCharacterOffset(document->text, static_cast<int>(position));
	}

	int ErrorLine(const std::string_view text, const std::string& name)
	{
		const auto prefix = name + ":";
		const size_t found = text.find(prefix);
		if (found == std::string_view::npos)
			return 0;

		int line = 0;
		std::from_chars(text.data() + found + prefix.size(), text.data() + text.size(), line);

		return line;
	}

	void AddOutput(const std::string& text, const bool isError)
	{
		size_t position = 0;

		while (position <= text.size())
		{
			const size_t lineEnd = std::min(text.find('\n', position), text.size());

			if (lineEnd > position || lineEnd < text.size())
				output.push_back({ WithSpaces(std::string_view(text).substr(position, lineEnd - position)), isError });

			position = lineEnd + 1;
		}

		if (output.size() > maximumOutputLines)
			output.erase(output.begin(), output.end() - maximumOutputLines);

		outputChanged = true;
	}

	void SetStatus(Rml::String text)
	{
		if (text == statusText)
			return;

		statusText = std::move(text);
		State::Dirty("script_status");
	}

	void ReceiveOutput(ScriptRun& run, const std::string& text)
	{
		const std::scoped_lock lock(run.mutex);

		run.pendingLines.push_back(text);

		if (run.pendingLines.size() > maximumOutputLines)
		{
			run.pendingLines.pop_front();
			run.droppedLines++;
		}
	}

	void RunScript()
	{
		auto* document = CurrentDocument();

		if (!document || scriptRun)
			return;

		if (!State::process)
		{
			State::ShowToast("Attach to a game first");
			return;
		}

		if (!Save(*document))
			return;

		ScanFiles();
		RefreshFiles();

		output.clear();
		outputChanged = true;

		document->errorLine = 0;
		linesChanged = true;
		stopping = false;

		scriptRun = std::make_unique<ScriptRun>();
		scriptRun->name = document->name;
		scriptRun->startTime = Clock::now();
		scriptRun->engine = handlers.createEngine();
		scriptRun->engine->RemoveTimeLimit();
		scriptRun->engine->SetOutputHandler([run = scriptRun.get()](const std::string& text) { ReceiveOutput(*run, text); });

		scriptRun->worker = std::jthread([run = scriptRun.get(), source = document->text]
		{
			auto result = run->engine->Run(source, "@" + run->name);

			{
				const std::scoped_lock lock(run->mutex);
				run->result = std::move(result);
			}

			Window::Wake();
		});

		State::Dirty("script_running");
		State::Dirty("script_stopping");
	}

	void StopScript()
	{
		if (!scriptRun)
			return;

		stopping = true;
		scriptRun->engine->RequestStop();

		State::Dirty("script_stopping");
	}

	void FinishRun(const ScriptResult& result)
	{
		const auto seconds = std::chrono::duration<double>(Clock::now() - scriptRun->startTime).count();
		const auto name = scriptRun->name;

		scriptRun->worker.join();
		scriptRun.reset();
		stopping = false;

		if (!result.returnValue.empty())
			AddOutput("Returned: " + result.returnValue, false);

		if (!result.succeeded && !result.stopped)
		{
			AddOutput(result.error, true);

			if (auto* document = FindDocument(name))
				document->errorLine = ErrorLine(result.error, name);

			linesChanged = true;
		}

		SetStatus(std::format("{} {} {:.2f} s", name, result.stopped ? "stopped after" : result.succeeded ? "finished in" : "failed after", seconds));

		State::Dirty("script_running");
		State::Dirty("script_stopping");
	}

	void UpdateRun()
	{
		if (!scriptRun)
			return;

		std::deque<std::string> lines;
		std::optional<ScriptResult> result;
		size_t droppedLines = 0;

		{
			const std::scoped_lock lock(scriptRun->mutex);

			lines.swap(scriptRun->pendingLines);
			result = std::move(scriptRun->result);
			droppedLines = std::exchange(scriptRun->droppedLines, 0);
		}

		if (droppedLines > 0)
			AddOutput(std::format("... {} lines were printed too fast to show", droppedLines), true);

		for (const auto& line : lines)
			AddOutput(line, false);

		if (result)
		{
			FinishRun(*result);
			return;
		}

		const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - scriptRun->startTime).count();
		SetStatus(std::format("{} is running, {}:{:02}", scriptRun->name, seconds / 60, seconds % 60));
	}

	void ExportScript()
	{
		const auto* document = CurrentDocument();

		if (!document || !handlers.canExport())
			return;

		const auto written = handlers.exportScript(document->text, document->name);

		output.clear();
		AddOutput(written ? *written : "This script can't be exported to C++:\n" + written.error(), !written);
	}

	void CheckFiles()
	{
		const auto now = Clock::now();
		if (now < nextFileCheck)
			return;

		nextFileCheck = now + fileCheckInterval;

		ScanFiles();

		auto* document = CurrentDocument();

		if (document && document->text == document->savedText)
		{
			std::error_code errorCode;
			const auto path = PathOf(document->name);
			const auto fileTime = std::filesystem::last_write_time(path, errorCode);

			if (!errorCode && fileTime != document->fileTime)
			{
				document->fileTime = fileTime;

				const auto source = ReadFile(path);

				if (source && WithSpaces(*source) != document->text)
				{
					document->undo.push_back({ document->text, document->cursor });
					SetText(*document, *source);
					ShowDocument();
				}
			}
		}

		RefreshFiles();
	}

	void UpdateLines()
	{
		const auto* document = CurrentDocument();
		auto* editor = EditorElement();

		if (!document || !editor || editor->GetClientHeight() <= 0.0f)
			return;

		const float linePixels = lineHeight * Interface::GetContext()->GetDensityIndependentPixelRatio();
		const float scrollTop = editor->GetScrollTop();
		const auto newFirst = static_cast<size_t>(std::max(0.0f, std::floor(scrollTop / linePixels)));
		const auto newVisible = static_cast<size_t>(std::ceil(editor->GetClientHeight() / linePixels)) + 1;

		auto newTop = std::format("{}px", static_cast<float>(newFirst) * linePixels - scrollTop);
		auto newLeft = std::format("{}px", -editor->GetScrollLeft());

		if (newTop != linesTop)
		{
			linesTop = std::move(newTop);
			State::Dirty("script_lines_top");
		}

		if (newLeft != linesLeft)
		{
			linesLeft = std::move(newLeft);
			State::Dirty("script_lines_left");
		}

		if (!linesChanged && newFirst == firstLine && newVisible == visibleLines)
			return;

		linesChanged = false;
		firstLine = newFirst;
		visibleLines = newVisible;

		lineRows.clear();

		for (size_t index = firstLine; index < std::min(firstLine + visibleLines, highlightedLines.size()); index++)
		{
			const int number = static_cast<int>(index) + 1;

			lineRows.push_back({ number, highlightedLines[index], number == document->errorLine });
		}

		State::Dirty("script_lines");
	}

	void UpdateOutput()
	{
		if (outputChanged)
		{
			outputList.ScrollToEnd();
			State::Dirty("script_output_count");
		}

		const bool moved = outputList.Update(output.size());

		if (!moved && !outputChanged)
			return;

		outputChanged = false;

		outputRows.assign(output.begin() + static_cast<ptrdiff_t>(outputList.First()), output.begin() + static_cast<ptrdiff_t>(outputList.Last()));
		State::Dirty("script_output");
	}

	void OpenScreen()
	{
		if (State::screen != "scripts")
			previousScreen = State::screen;

		State::SetScreen("scripts");

		ScanFiles();

		if (CurrentDocument())
			ShowDocument();
		else if (!fileNames.empty())
			SelectScript(fileNames.front());
		else
			CreateScript("Script", starterScript);
	}

	void CopyOutput()
	{
		std::string text;

		for (const auto& row : output)
			text += row.text + "\n";

		State::CopyText(text, "Copied the output");
	}

	void ScriptAction(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& arguments)
	{
		const auto action = WindowHelpers::ArgumentString(arguments, 0);

		if (action != "delete" && deleteArmed)
		{
			deleteArmed = false;
			State::Dirty("script_delete_armed");
		}

		if (action == "open_screen")
			OpenScreen();
		else if (action == "close_screen")
		{
			SaveIfChanged();
			State::SetScreen(previousScreen);
		}
		else if (action == "select")
			SelectScript(WindowHelpers::ArgumentString(arguments, 1));
		else if (action == "example")
			OpenExample(WindowHelpers::ArgumentString(arguments, 1));
		else if (action == "new")
			CreateScript("Script", starterScript);
		else if (action == "rename")
			RenameScript();
		else if (action == "delete")
			DeleteScript();
		else if (action == "run")
			RunScript();
		else if (action == "stop")
			StopScript();
		else if (action == "export")
			ExportScript();
		else if (action == "clear")
		{
			output.clear();
			outputChanged = true;
		}
		else if (action == "copy")
			CopyOutput();
		else if (action == "jump")
			JumpToLine(ErrorLine(WindowHelpers::ArgumentString(arguments, 1), selectedName));
	}

	bool HandleEditorKey(Document& document, const Rml::Input::KeyIdentifier key, const bool controlDown, const bool shiftDown)
	{
		if (key == Rml::Input::KI_TAB && !controlDown)
		{
			Rml::String selectedText;
			EditorElement()->GetSelection(nullptr, nullptr, &selectedText);

			if (shiftDown)
				Unindent(document);
			else if (selectedText.contains('\n'))
				IndentLines(document);
			else
				InsertText(document, indentText);

			return true;
		}

		if (!controlDown)
			return false;

		switch (key)
		{
		case Rml::Input::KI_Z: StepHistory(document, shiftDown ? document.redo : document.undo, shiftDown ? document.undo : document.redo); return true;
		case Rml::Input::KI_Y: StepHistory(document, document.redo, document.undo); return true;
		case Rml::Input::KI_OEM_2: ToggleComment(document); return true;

		case Rml::Input::KI_V:
		{
			Rml::String clipboardText;
			Rml::GetSystemInterface()->GetClipboardText(clipboardText);

			InsertText(document, WithSpaces(clipboardText));
			return true;
		}

		default: return false;
		}
	}
}

void ScriptWindow::SetHandlers(Handlers newHandlers)
{
	handlers = std::move(newHandlers);
}

void ScriptWindow::Bind(Rml::DataModelConstructor& constructor)
{
	if (auto tokenHandle = constructor.RegisterStruct<LuaText::Token>())
	{
		tokenHandle.RegisterMember("text", &LuaText::Token::text);
		tokenHandle.RegisterMember("style", &LuaText::Token::style);
	}

	constructor.RegisterArray<std::vector<LuaText::Token>>();

	if (auto lineHandle = constructor.RegisterStruct<LineRow>())
	{
		lineHandle.RegisterMember("number", &LineRow::number);
		lineHandle.RegisterMember("tokens", &LineRow::tokens);
		lineHandle.RegisterMember("error", &LineRow::hasError);
	}

	constructor.RegisterArray<std::vector<LineRow>>();

	if (auto fileHandle = constructor.RegisterStruct<FileRow>())
	{
		fileHandle.RegisterMember("name", &FileRow::name);
		fileHandle.RegisterMember("example", &FileRow::isExample);
		fileHandle.RegisterMember("selected", &FileRow::isSelected);
		fileHandle.RegisterMember("modified", &FileRow::isModified);
	}

	constructor.RegisterArray<std::vector<FileRow>>();

	if (auto outputHandle = constructor.RegisterStruct<OutputRow>())
	{
		outputHandle.RegisterMember("text", &OutputRow::text);
		outputHandle.RegisterMember("error", &OutputRow::isError);
	}

	constructor.RegisterArray<std::vector<OutputRow>>();

	constructor.Bind("script_files", &fileRows);
	constructor.Bind("script_lines", &lineRows);
	constructor.Bind("script_lines_top", &linesTop);
	constructor.Bind("script_lines_left", &linesLeft);
	constructor.Bind("script_output", &outputRows);
	constructor.Bind("script_name", &nameDraft);
	constructor.Bind("script_status", &statusText);
	constructor.Bind("script_delete_armed", &deleteArmed);
	constructor.Bind("script_stopping", &stopping);

	outputList.Bind(constructor, "script_output_top", "script_output_bottom");

	constructor.BindFunc("script_output_count", [](Rml::Variant& value) { value = static_cast<int>(output.size()); });
	constructor.BindFunc("script_running", [](Rml::Variant& value) { value = IsRunning(); });
	constructor.BindFunc("script_can_export", [](Rml::Variant& value) { value = handlers.canExport && handlers.canExport(); });

	constructor.BindEventCallback("script", &ScriptAction);
}

void ScriptWindow::Update()
{
	UpdateRun();

	if (State::screen != "scripts")
		return;

	ReadEditor();
	CheckFiles();

	auto* editor = EditorElement();

	if (pendingCursor && editor && editor->IsVisible(true) && editor->GetClientHeight() > 0.0f)
	{
		editor->Focus();
		editor->SetSelectionRange(*pendingCursor, *pendingCursor);
		pendingCursor.reset();
	}

	UpdateLines();
	UpdateOutput();
}

bool ScriptWindow::HandleKey(Rml::Event& event)
{
	if (State::screen != "scripts" || !State::dialog.empty())
		return false;

	const auto key = static_cast<Rml::Input::KeyIdentifier>(event.GetParameter<int>("key_identifier", 0));
	const bool controlDown = event.GetParameter<int>("ctrl_key", 0) != 0;
	const bool shiftDown = event.GetParameter<int>("shift_key", 0) != 0;
	const bool isEnter = key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER;

	ReadEditor();

	if (key == Rml::Input::KI_F5 && shiftDown)
	{
		StopScript();
		return true;
	}

	if (key == Rml::Input::KI_F5 || (controlDown && isEnter))
	{
		RunScript();
		return true;
	}

	auto* document = CurrentDocument();

	if (controlDown && key == Rml::Input::KI_S && document)
	{
		if (Save(*document))
			State::ShowToast("Saved " + State::DisplayPath(PathOf(document->name)));

		ScanFiles();
		RefreshFiles();
		return true;
	}

	return document && IsEditorFocused() && HandleEditorKey(*document, key, controlDown, shiftDown);
}

bool ScriptWindow::IsRunning()
{
	return scriptRun != nullptr;
}

void ScriptWindow::Shutdown()
{
	StopScript();

	if (scriptRun)
	{
		scriptRun->worker.join();
		scriptRun.reset();
	}

	for (auto& document : documents)
	{
		if (document.text != document.savedText)
			Save(document);
	}
}
