#include "Core/Export/PackageSorter.hpp"

#include "Core/Base/Logger.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace PackageSorter
{
	namespace
	{
		bool IsByValueStructKind(const PropertyKind kind)
		{
			return kind != PropertyKind::ObjectProperty && kind != PropertyKind::ClassProperty;
		}

		Reflection::Struct* StructOf(const Reflection::TypeInfo* info)
		{
			if (!info)
				return nullptr;

			if (info->kind != Reflection::TypeKind::Class && info->kind != Reflection::TypeKind::Struct)
				return nullptr;

			return info->structure;
		}

		bool MergePackages(std::vector<MergedPackage>& mergedPackages, DumpProgress& progress)
		{
			Logger::Log(LogLevel::Info, "SORTER", "Merging packages...");

			bool anyMergeFound = false;

			do
			{
				if (progress.IsCancelled())
					return false;

				progress.Begin(static_cast<int64_t>(mergedPackages.size()));
				anyMergeFound = false;

				std::vector<MergedPackage> nextPackages;
				std::vector<MergedPackage> newlyMergedPackages;
				std::vector<std::string> skippedPackages;

				for (auto& candidate : mergedPackages)
				{
					if (std::ranges::find(skippedPackages, candidate.package.packageName) != skippedPackages.end())
						continue;

					bool mergeFound = false;

					for (auto* dependencyPackage : candidate.package.dependencyPackages)
					{
						for (auto* dependencyOfDependency : dependencyPackage->dependencyPackages)
						{
							if (std::ranges::find(candidate.mergedPackages, dependencyOfDependency) == candidate.mergedPackages.end())
								continue;

							Logger::Log(LogLevel::Info, "MDK GEN", "merge found with %s and %s origin %s", dependencyPackage->packageName.c_str(), dependencyOfDependency->packageName.c_str(), candidate.package.packageName.c_str());

							anyMergeFound = true;
							mergeFound = true;

							candidate.mergedPackages.push_back(dependencyPackage);
							skippedPackages.push_back(dependencyPackage->packageName);

							break;
						}
					}

					skippedPackages.push_back(candidate.package.packageName);

					if (mergeFound)
					{
						MergedPackage merged;
						merged.package.index = static_cast<int>(mergedPackages.size() + 100 + newlyMergedPackages.size());

						std::set<Reflection::Package*> totalDependencies;
						std::string mergedName = "merged";

						for (const auto* sourcePackage : candidate.mergedPackages)
						{
							mergedName += "_" + sourcePackage->packageName;

							merged.package.enums.insert(merged.package.enums.end(), sourcePackage->enums.begin(), sourcePackage->enums.end());
							merged.package.combinedStructsAndClasses.insert(merged.package.combinedStructsAndClasses.end(), sourcePackage->combinedStructsAndClasses.begin(), sourcePackage->combinedStructsAndClasses.end());

							for (auto* dependencyPackage : sourcePackage->dependencyPackages)
							{
								if (std::ranges::find(candidate.mergedPackages, dependencyPackage) == candidate.mergedPackages.end())
									totalDependencies.insert(dependencyPackage);
							}
						}

						merged.mergedPackages = candidate.mergedPackages;
						merged.package.packageName = mergedName;
						merged.package.dependencyPackages.insert(totalDependencies.begin(), totalDependencies.end());

						nextPackages.push_back(merged);
						newlyMergedPackages.push_back(merged);
					}
					else
						nextPackages.push_back(candidate);

					progress.Advance();
				}

				mergedPackages.clear();

				if (newlyMergedPackages.empty())
				{
					mergedPackages = std::move(nextPackages);
					continue;
				}

				std::unordered_set<int> blacklistedPackages;

				for (const auto& merged : newlyMergedPackages)
				{
					if (blacklistedPackages.contains(merged.package.index))
						continue;

					const std::unordered_set<const Reflection::Package*> mergedElements(merged.mergedPackages.begin(), merged.mergedPackages.end());

					for (const auto& comparedPackage : nextPackages)
					{
						if (blacklistedPackages.contains(comparedPackage.package.index) || comparedPackage.package.index == merged.package.index)
							continue;

						for (const auto* sourcePackage : comparedPackage.mergedPackages)
						{
							if (mergedElements.contains(sourcePackage))
							{
								blacklistedPackages.insert(comparedPackage.package.index);
								break;
							}
						}
					}
				}

				for (auto& comparedPackage : nextPackages)
				{
					if (!blacklistedPackages.contains(comparedPackage.package.index))
						mergedPackages.push_back(std::move(comparedPackage));
				}
			} while (anyMergeFound);

			return true;
		}

		bool ReorderStructs(std::vector<MergedPackage>& mergedPackages, DumpProgress& progress)
		{
			Logger::Log(LogLevel::Info, "SORTER", "Reordering structs");

			bool didReordering = false;
			int iteration = 0;

			do
			{
				if (progress.IsCancelled())
					return false;

				progress.Begin(static_cast<int64_t>(mergedPackages.size()));
				Logger::Log(LogLevel::Info, "SORTER", "%d", iteration++);
				didReordering = false;

				for (auto& [sourcePackages, package] : mergedPackages)
				{
					std::vector<Reflection::Struct*> orderedStructs;

					for (auto* item : package.combinedStructsAndClasses)
					{
						if (std::ranges::find(orderedStructs, item) == orderedStructs.end())
							orderedStructs.push_back(item);

						auto currentIt = std::ranges::find(orderedStructs, item);

						auto fixOrder = [&](Reflection::Struct* neededStruct)
						{
							if (std::ranges::find(sourcePackages, neededStruct->owningPackage) == sourcePackages.end())
								return;

							const auto neededIt = std::ranges::find(orderedStructs, neededStruct);

							if (neededIt <= currentIt)
								return;

							didReordering = true;

							if (neededIt == orderedStructs.end())
							{
								Logger::Log(LogLevel::Debug, "SORTER", "%d - %s: added %s before %s", iteration, package.packageName.c_str(), neededStruct->cppName.c_str(), (*currentIt)->cppName.c_str());

								orderedStructs.insert(currentIt, neededStruct);
								currentIt = std::ranges::find(orderedStructs, item);

								return;
							}

							auto* movedStruct = *neededIt;

							Logger::Log(LogLevel::Debug, "SORTER", "%d - %s: added %s before %s", iteration, package.packageName.c_str(), movedStruct->cppName.c_str(), (*currentIt)->cppName.c_str());

							orderedStructs.erase(neededIt);
							orderedStructs.insert(currentIt, movedStruct);
							currentIt = std::ranges::find(orderedStructs, item);
						};

						if (item->inherited)
							fixOrder(item->supers[0]);

						for (size_t memberIndex = 0; memberIndex < item->cookedMembers.size(); memberIndex++)
						{
							const auto& member = item->CookedMember(memberIndex);

							if (!member.type.clickable || !IsByValueStructKind(member.type.kind) || !member.type.info)
								continue;

							if (auto* memberStruct = StructOf(member.type.info))
								fixOrder(memberStruct);

							for (const auto& subType : member.type.subTypes)
							{
								if (!subType.info || !IsByValueStructKind(subType.kind))
									continue;

								if (auto* subStruct = StructOf(subType.info))
									fixOrder(subStruct);
							}
						}
					}

					package.combinedStructsAndClasses = std::move(orderedStructs);

					progress.Advance();
				}
			} while (didReordering);

			return true;
		}

		enum class VisitState
		{
			Unvisited,
			Visiting,
			Done,
		};

		struct PackageGraph
		{
			std::vector<MergedPackage>& packages;
			std::vector<std::vector<size_t>> dependencies;
			std::vector<VisitState> states;
			std::vector<MergedPackage*> orderedPackages;
			std::vector<std::string> cyclicImports;
		};

		void VisitPackage(PackageGraph& graph, const size_t packageIndex)
		{
			graph.states[packageIndex] = VisitState::Visiting;

			for (const size_t dependencyIndex : graph.dependencies[packageIndex])
			{
				if (graph.states[dependencyIndex] == VisitState::Unvisited)
				{
					VisitPackage(graph, dependencyIndex);
					continue;
				}

				if (graph.states[dependencyIndex] == VisitState::Visiting)
				{
					graph.cyclicImports.push_back(
					    graph.packages[packageIndex].package.packageName + " -> " + graph.packages[dependencyIndex].package.packageName);
				}
			}

			graph.states[packageIndex] = VisitState::Done;
			graph.orderedPackages.push_back(&graph.packages[packageIndex]);
		}

		std::vector<MergedPackage*> ReorderPackages(std::vector<MergedPackage>& mergedPackages, DumpProgress& progress)
		{
			Logger::Log(LogLevel::Info, "MDK GEN", "Reordering packages");

			std::unordered_map<const Reflection::Package*, size_t> owningPackages;

			for (size_t packageIndex = 0; packageIndex < mergedPackages.size(); packageIndex++)
			{
				for (const auto* sourcePackage : mergedPackages[packageIndex].mergedPackages)
					owningPackages.emplace(sourcePackage, packageIndex);
			}

			PackageGraph graph{ mergedPackages, std::vector<std::vector<size_t>>(mergedPackages.size()), std::vector<VisitState>(mergedPackages.size(), VisitState::Unvisited), {}, {} };

			for (size_t packageIndex = 0; packageIndex < mergedPackages.size(); packageIndex++)
			{
				auto& dependencies = graph.dependencies[packageIndex];

				for (const auto* dependencyPackage : mergedPackages[packageIndex].package.dependencyPackages)
				{
					const auto owner = owningPackages.find(dependencyPackage);

					if (owner == owningPackages.end() || owner->second == packageIndex)
						continue;

					if (std::ranges::find(dependencies, owner->second) == dependencies.end())
						dependencies.push_back(owner->second);
				}
			}

			graph.orderedPackages.reserve(mergedPackages.size());
			progress.Begin(static_cast<int64_t>(mergedPackages.size()));

			for (size_t packageIndex = 0; packageIndex < mergedPackages.size(); packageIndex++)
			{
				if (progress.IsCancelled())
					return {};

				if (graph.states[packageIndex] == VisitState::Unvisited)
					VisitPackage(graph, packageIndex);

				progress.Advance();
			}

			for (const auto& cyclicImport : graph.cyclicImports)
				Logger::Log(LogLevel::Error, "MDK GEN", "Cyclic package import %s, the dependency is included after its user", cyclicImport.c_str());

			progress.Finish();

			return graph.orderedPackages;
		}
	}

	std::vector<MergedPackage*> Sort(const Reflection::Database& database, std::vector<MergedPackage>& mergedPackages, DumpProgress& progress)
	{
		mergedPackages.clear();
		mergedPackages.reserve(database.Packages().size());

		for (const auto& package : database.Packages())
			mergedPackages.push_back(MergedPackage{ { &package }, package });

		if (!MergePackages(mergedPackages, progress))
			return {};

		if (!ReorderStructs(mergedPackages, progress))
			return {};

		return ReorderPackages(mergedPackages, progress);
	}
}
