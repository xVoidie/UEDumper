#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineStructs.hpp"

class SDKGeneration
{
	static inline bool completed;

	static inline std::filesystem::path SDKPath{};

	static inline std::vector<std::string> allnames{};

	static inline int undefinedCnt = 0;

	static void generateBasicType();

public:
	SDKGeneration();

	static void printCredits(std::ofstream& stream);

	static void generatePackage(std::ofstream& stream, const EngineStructs::Package& package, int featureFlags, std::unordered_map<std::string, std::string>& originalPackageToMerged);

	static void Generate(int& progressDone, int& totalProgress, int featureFlags);
};
