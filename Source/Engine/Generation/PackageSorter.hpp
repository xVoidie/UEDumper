#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineStructs.hpp"
#include "Common/Logger.hpp"
#include "Engine/Core/EngineCore.hpp"

struct MergedPackage
{
	std::vector<EngineStructs::Package*> mergedPackages;
	EngineStructs::Package package;
};

inline std::vector<MergedPackage*> sortPackages(int& progressDone, int& totalProgress, std::vector<MergedPackage>& newPackages)
{
	for (auto& pack : EngineCore::getPackages())
	{
		MergedPackage p;
		p.mergedPackages = { &pack };
		p.package = pack;
		newPackages.push_back(p);
	}

	totalProgress = newPackages.size();

	bool anyMergeFound = false;

	Logger::log(LogLevel::Info, "SORTER", "Merging packages...");

	do
	{
		progressDone = 0;
		anyMergeFound = false;

		std::vector<MergedPackage> _newPackages{};

		std::vector<MergedPackage> mergePackages{};

		std::vector<std::string> skippedPackageDueToMerge{};

		std::vector<std::string> packagesThatHaveBeenMerged{};

		for (auto& pack : newPackages)
		{
			if (std::ranges::find(skippedPackageDueToMerge, pack.package.packageName) != skippedPackageDueToMerge.end())
				continue;

			bool mergefound = false;

			for (auto dependencyPackage : pack.package.dependencyPackages)
			{
				for (auto& dependencyOfDependencyPackage : dependencyPackage->dependencyPackages)
				{
					if (std::ranges::find(pack.mergedPackages, dependencyOfDependencyPackage) == pack.mergedPackages.end())
						continue;

					Logger::log(LogLevel::Info, "MDK GEN",
					            "merge found with %s and %s origin %s", dependencyPackage->packageName.c_str(), dependencyOfDependencyPackage->packageName.c_str(), pack.package.packageName.c_str());

					anyMergeFound = true;
					mergefound = true;

					pack.mergedPackages.push_back(dependencyPackage);
					skippedPackageDueToMerge.push_back(dependencyPackage->packageName);

					break;
				}
			}

			skippedPackageDueToMerge.push_back(pack.package.packageName);

			if (mergefound)
			{
				MergedPackage p;

				p.package.index = newPackages.size() + 100 + mergePackages.size();

				std::set<EngineStructs::Package*> totalDependencyPackage;
				std::string name = "merged";

				for (auto& mergedpack : pack.mergedPackages)
				{
					name += "_" + mergedpack->packageName;

					p.package.enums.insert(p.package.enums.end(), mergedpack->enums.begin(), mergedpack->enums.end());
					p.package.combinedStructsAndClasses.insert(p.package.combinedStructsAndClasses.end(), mergedpack->combinedStructsAndClasses.begin(), mergedpack->combinedStructsAndClasses.end());
					for (auto& dependencyPackage : mergedpack->dependencyPackages)
					{
						if (std::ranges::find(pack.mergedPackages, dependencyPackage) == pack.mergedPackages.end())
						{
							totalDependencyPackage.insert(dependencyPackage);
						}
					}
				}

				p.mergedPackages.insert(p.mergedPackages.end(), pack.mergedPackages.begin(), pack.mergedPackages.end());
				p.package.packageName = name;

				for (auto& dependencyPackage : totalDependencyPackage)
				{
					p.package.dependencyPackages.insert(dependencyPackage);
				}
				_newPackages.push_back(p);
				mergePackages.push_back(p);
			}

			else
				_newPackages.push_back(pack);

			progressDone++;
		}

		newPackages.clear();

		if (mergePackages.size() > 0)
		{
			std::vector<MergedPackage> cleanedPackages{};

			std::unordered_set<int> blacklistedPkgs;

			for (auto& pack : mergePackages)
			{
				if (blacklistedPkgs.contains(pack.package.index))
					continue;

				for (auto& cmpPack : _newPackages)
				{
					if (blacklistedPkgs.contains(cmpPack.package.index))
						continue;

					if (cmpPack.package.index == pack.package.index)
						continue;

					std::unordered_set elements(pack.mergedPackages.begin(), pack.mergedPackages.end());

					for (const auto& p1 : cmpPack.mergedPackages)
					{
						if (elements.contains(p1))
						{
							blacklistedPkgs.insert(cmpPack.package.index);
							break;
						}
					}
				}
			}

			for (auto& cmpPack : _newPackages)
			{
				if (blacklistedPkgs.contains(cmpPack.package.index))
					continue;

				cleanedPackages.push_back(cmpPack);
			}

			newPackages.insert(newPackages.end(), cleanedPackages.begin(), cleanedPackages.end());
		}
		else
			newPackages.insert(newPackages.end(), _newPackages.begin(), _newPackages.end());

	} while (anyMergeFound);

	progressDone = 0;
	totalProgress = newPackages.size();

	Logger::log(LogLevel::Info, "SORTER", "Reordering structs");

	bool didReordering = false;
	int kk = 0;
	do
	{
		Logger::log(LogLevel::Info, "SORTER", "%d", kk++);
		didReordering = false;

		for (auto& [mergedPackages, package] : newPackages)
		{
			std::vector<EngineStructs::Struct*> orderedStructsAndClasses;

			for (auto& item : package.combinedStructsAndClasses)
			{
				auto currentIt = std::ranges::find(
				    orderedStructsAndClasses, item);

				if (currentIt == orderedStructsAndClasses.end())
				{
					orderedStructsAndClasses.push_back(item);
				}

				currentIt = std::ranges::find(
				    orderedStructsAndClasses, item);
				auto fixOrder = [&](EngineStructs::Struct* neededStruct) mutable
				{
					if (std::ranges::find(mergedPackages, neededStruct->owningPackage) == mergedPackages.end())
						return;

					const auto neededIt = std::ranges::find(orderedStructsAndClasses, neededStruct);

					if (neededIt <= currentIt)
						return;

					didReordering = true;

					if (neededIt == orderedStructsAndClasses.end())
					{
						printf("%d - %s: added %s before %s\n", kk, package.packageName.c_str(), neededStruct->cppName.c_str(), (*currentIt)->cppName.c_str());

						orderedStructsAndClasses.insert(currentIt, neededStruct);
						currentIt = std::ranges::find(
						    orderedStructsAndClasses, item);

						return;
					}

					const auto it = *neededIt;

					printf("%d - %s: added %s before %s\n", kk, package.packageName.c_str(), it->cppName.c_str(), (*currentIt)->cppName.c_str());
					orderedStructsAndClasses.erase(neededIt);

					orderedStructsAndClasses.insert(currentIt, it);
					currentIt = std::ranges::find(
					    orderedStructsAndClasses, item);
				};

				if (item->inherited)
				{
					fixOrder(item->supers[0]);
				}

				for (int i = 0; i < item->cookedMembers.size(); i++)
				{
					const auto member = item->getMemberForIndex(i);

					if (!member->type.clickable)
						continue;

					if (member->type.propertyType == PropertyType::ObjectProperty || member->type.propertyType == PropertyType::ClassProperty)
						continue;

					auto info = member->type.info;
					if (!info || !info->valid)
						continue;

					if (info->type == ObjectInfo::OI_Class || info->type == ObjectInfo::OI_Struct)
					{
						auto typeItem = static_cast<EngineStructs::Struct*>(info->target);
						fixOrder(typeItem);
					}

					for (auto& sub : member->type.subTypes)
					{
						auto subInfo = sub.info;
						if (!subInfo || !subInfo->valid)
							continue;

						if (sub.propertyType == PropertyType::ObjectProperty || sub.propertyType == PropertyType::ClassProperty)
							continue;

						if (subInfo->type == ObjectInfo::OI_Class || subInfo->type == ObjectInfo::OI_Struct)
						{
							auto typeItem = static_cast<EngineStructs::Struct*>(subInfo->target);
							fixOrder(typeItem);
						}
					}
				}
			}

			std::vector<EngineStructs::Struct*> newitems;
			for (auto& pair : orderedStructsAndClasses)
			{
				newitems.push_back(pair);
			}
			package.combinedStructsAndClasses.clear();
			package.combinedStructsAndClasses.insert(package.combinedStructsAndClasses.begin(), newitems.begin(), newitems.end());

			progressDone++;
		}

	} while (didReordering);

	Logger::log(LogLevel::Info, "MDK GEN", "Reordering packages");
	std::vector<MergedPackage*> orderedPackages;

	constexpr auto one_thousand = 1000;

	constexpr auto maxIterations = 20 * one_thousand;
	progressDone = 0;
	totalProgress = maxIterations;

	do
	{
		progressDone++;

		didReordering = false;

		for (auto& p : newPackages)
		{
			Logger::log(LogLevel::Info, "MDK GEN", "fixing package imports of %s", p.package.packageName.c_str());
			auto currentPackageIt = std::ranges::find(
			    orderedPackages, &p);

			if (currentPackageIt == orderedPackages.end())
			{
				orderedPackages.push_back(&p);
				currentPackageIt = orderedPackages.end() - 1;
			}
			for (auto& neighbour : p.package.dependencyPackages)
			{
				for (auto& p_ : newPackages)
				{
					if (std::ranges::find(p_.mergedPackages, neighbour) != p_.mergedPackages.end())
					{
						auto neededPackageIt = std::ranges::find(orderedPackages, &p_);

						if (neededPackageIt > currentPackageIt)
						{
							didReordering = true;

							if (neededPackageIt == orderedPackages.end())
							{
								orderedPackages.insert(currentPackageIt, &p_);
								currentPackageIt = std::ranges::find(
								    orderedPackages, &p);
								break;
							}

							auto it = *neededPackageIt;

							orderedPackages.erase(neededPackageIt);

							currentPackageIt = std::ranges::find(
							    orderedPackages, &p);

							orderedPackages.insert(currentPackageIt, it);
							currentPackageIt = std::ranges::find(
							    orderedPackages, &p);
							break;
						}
					}
				}
			}
		}
	} while (didReordering && progressDone < totalProgress);
	if (didReordering)
	{
		Logger::log(LogLevel::Error, "MDK GEN", "Unable to resolve cyclic import dependencies after %.2fK iterations", progressDone / one_thousand);
	}
	else
	{
		Logger::log(LogLevel::Info, "MDK GEN", "Converged imports after %.2fK iterations", progressDone / one_thousand);
		progressDone = totalProgress;
	}

	return orderedPackages;
}
