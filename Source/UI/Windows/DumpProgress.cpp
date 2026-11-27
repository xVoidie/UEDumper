#include "UI/Windows/DumpProgress.hpp"

#include "Common/Logger.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Core/ObjectsManager.hpp"
#include "Settings/EngineSettings.hpp"

#include "UI/Theme.hpp"
#include "UI/Widgets.hpp"
#include "UI/Platform/Window.hpp"
#include "UI/Textures.hpp"
#include "Memory/Memory.hpp"

windows::DumpProgress::DumpProgress()
{
}

bool windows::DumpProgress::render()
{
	if (bAlreadyCompleted) return true;

	static dumpProgress GObjectPtrs{};
	static dumpProgress UBigObjects{};
	static dumpProgress FNames{};
	static dumpProgress packages{};

	static uint64_t startDumpTime = 0;

	static bool callOnce = false;
	static bool errorOccurred = false;
	static std::string errorMessage = "";

	if (!callOnce)
	{
		callOnce = true;

		std::thread([]
		            {
			bIsBusy = true;
			Logger::log(LogLevel::Info, "DUMPPROGRESS", "Starting dump...");
			startDumpTime = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());

			EngineCore();

			if (!EngineCore::initSuccess())
			{
				errorMessage = Logger::getLastLogMessage();
				Logger::log(LogLevel::Error, "DUMPPROGRESS", "Failed to initialize EngineCore!");
				errorOccurred = true;
				return;
			}

			ObjectsManager();

			if (ObjectsManager::CRITICAL_STOP_CALLED())
			{
				Logger::log(LogLevel::Error, "DUMPPROGRESS", "Failed to initialize EngineCore!");
				errorOccurred = true;
				errorMessage = ObjectsManager::getErrorMessage();
				return;
			}

			ObjectsManager::copyGObjectPtrs(GObjectPtrs.finishedBytes, GObjectPtrs.totalBytes, GObjectPtrs.status);

			if (GObjectPtrs.status != CopyStatus::CS_success || ObjectsManager::CRITICAL_STOP_CALLED())
			{
				Logger::log(LogLevel::Error, "DUMPPROGRESS", "No success at copyGObjectPtrs!");
				errorOccurred = true;
				errorMessage = ObjectsManager::getErrorMessage();
				return;
			}

			ObjectsManager::copyUBigObjects(UBigObjects.finishedBytes, UBigObjects.totalBytes, UBigObjects.status);

			if (UBigObjects.status != CopyStatus::CS_success || ObjectsManager::CRITICAL_STOP_CALLED())
			{
				Logger::log(LogLevel::Error, "DUMPPROGRESS", "No success at copyUBigObjects!");
				errorOccurred = true;
				errorMessage = ObjectsManager::getErrorMessage();
				return;
			}

			EngineCore::cacheFNames(FNames.finishedBytes, FNames.totalBytes, FNames.status);

			if (FNames.status != CopyStatus::CS_success || ObjectsManager::CRITICAL_STOP_CALLED())
			{
				Logger::log(LogLevel::Error, "DUMPPROGRESS", "No success at caching FNames!");
				errorOccurred = true;
				errorMessage = Logger::getLastLogMessage();
				return;
			}

			EngineCore::generatePackages(packages.finishedBytes, packages.totalBytes, packages.status);

			if (packages.status != CopyStatus::CS_success || ObjectsManager::CRITICAL_STOP_CALLED())
			{
				errorMessage = Logger::getLastLogMessage();
				Logger::log(LogLevel::Error, "DUMPPROGRESS", "No success at generating Packages!");
				errorOccurred = true;
				return;
			}

			Logger::log(LogLevel::Info, "DUMPPROGRESS", "Finished dumping!");

			bAlreadyCompleted = true;
			bIsBusy = false;
			Logger::log(LogLevel::Debug, "DUMPPROGRESS", "Finished everything with %d memory operations!", Memory::getTotalReads());

			ObjectsManager::setSDKGenerationDone();
			EngineSettings::setLiveEditor(true); })
		    .detach();
	}

	const ImVec2 bigWindow = Window::getSize();

	constexpr auto childSize = ImVec2(600, 240);
	ImGui::SetCursorPos(ImVec2(bigWindow.x / 2 - childSize.x / 2, bigWindow.y / 2 - childSize.y / 2));

	ImGui::BeginChild("DumpingChild", childSize, true, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollWithMouse);
	Widgets::placeInCenter("Dumping...");

	if (errorOccurred)
	{
		ImGui::SetCursorPosY(40);
		ImGui::Image(Textures::get("warninglogo"), ImVec2(150, 150));
		ImGui::SameLine();
		ImGui::BeginChild("ObjectsManagerTopMostCallbackChild", ImVec2(380, 150), false, ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::TextWrapped("Sorry! You ran into a unrecoverable error that forces the Dumper to close.");
		ImGui::TextWrapped(errorMessage.c_str());
		ImGui::EndChild();
		ImGui::Dummy(ImVec2(ImGui::GetWindowSize().x / 2 - 65, 0));
		ImGui::SameLine();
		if (ImGui::Button("Exit", ImVec2(90, 40)))
		{
			exit(EXIT_FAILURE);
		}
	}
	else
	{
		const auto elapsedSeconds = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()) - startDumpTime;
		const std::string elapsed = std::format("{:02}:{:02}", elapsedSeconds / 60, elapsedSeconds % 60);

		ImGui::Text("Dump in progress %s", elapsed.c_str());
		ImGui::SameLine();
		Widgets::spinner();
		float progress;

		if (GObjectPtrs.status != CopyStatus::CS_success && GObjectPtrs.status == CopyStatus::CS_busy)
		{
			progress = static_cast<float>(GObjectPtrs.finishedBytes) / GObjectPtrs.totalBytes;
			ImGui::Text("Caching gObject Pointers (%06lld/%06lld)", GObjectPtrs.finishedBytes, GObjectPtrs.totalBytes);
		}
		else if (UBigObjects.status != CopyStatus::CS_success && UBigObjects.status == CopyStatus::CS_busy)
		{
			progress = static_cast<float>(UBigObjects.finishedBytes) / UBigObjects.totalBytes;
			ImGui::Text("Caching UBigObjects (%06lld/%06lld)", UBigObjects.finishedBytes, UBigObjects.totalBytes);
		}
		else if (FNames.status != CopyStatus::CS_success && FNames.status == CopyStatus::CS_busy)
		{
			progress = static_cast<float>(FNames.finishedBytes) / FNames.totalBytes;
			ImGui::Text("Caching FNames (%06lld/%06lld)", FNames.finishedBytes, FNames.totalBytes);
		}
		else if (packages.status != CopyStatus::CS_success && packages.status == CopyStatus::CS_busy)
		{
			progress = static_cast<float>(packages.finishedBytes) / packages.totalBytes;
			ImGui::Text("Caching Packages (%03lld/%03lld)", packages.finishedBytes, packages.totalBytes);
		}
		else
		{
			ImGui::Text("Initializing...");

			goto skip;
		}

		ImGui::ProgressBar(progress, ImVec2(480, 30));
	skip:
		{
		}
		ImGui::TextWrapped(Logger::getLastLogMessage().c_str());
	}
	ImGui::EndChild();
	return false;
}

bool windows::DumpProgress::isBusy()
{
	return bIsBusy;
}

bool windows::DumpProgress::isAlreadyCompleted()
{
	return bAlreadyCompleted;
}
