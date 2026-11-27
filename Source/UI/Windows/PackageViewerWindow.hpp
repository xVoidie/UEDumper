#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Core/EngineStructs.hpp"

namespace windows
{
	class PackageViewerWindow
	{
	public:
		struct NavigationTab
		{
			std::vector<std::pair<void*, ObjectInfo::ObjectType>> tabIndex{};

			int currentVecIndex = 0;

			ObjectInfo::ObjectType currentType = ObjectInfo::ObjectType::OI_MAX;

			nlohmann::json toJson() const
			{
				nlohmann::json j;

				nlohmann::json tabindexes;
				for (int i = 0; i < tabIndex.size(); i++)
				{
					auto& idx = tabIndex[i];

					if (idx.second == ObjectInfo::ObjectType::OI_Struct || idx.second == ObjectInfo::ObjectType::OI_Class)
						tabindexes.push_back(static_cast<EngineStructs::Struct*>(idx.first)->cppName);

					else if (idx.second == ObjectInfo::ObjectType::OI_Function)
						tabindexes.push_back(static_cast<EngineStructs::Function*>(idx.first)->cppName);
					else if (idx.second == ObjectInfo::ObjectType::OI_Enum)
						tabindexes.push_back(static_cast<EngineStructs::Enum*>(idx.first)->cppName);
				}
				j["ti"] = tabindexes;
				j["cv"] = currentVecIndex;
				j["ct"] = currentType;

				return j;
			}

			static NavigationTab fromJson(const nlohmann::json& j)
			{
				NavigationTab n;
				for (const nlohmann::json& js : j["ti"])
				{
					if (const auto info = EngineCore::getInfoOfObject(js))
					{
						n.tabIndex.push_back(std::pair(info->target, info->type));
					}
				}

				n.currentVecIndex = j["cv"];
				n.currentType = j["ct"];
				return n;
			}
		};

		struct PackageTab
		{
			EngineStructs::Package* packageSelected = 0;
			ObjectInfo::ObjectType typeSelected = ObjectInfo::ObjectType::OI_MAX;
			void* itemSelected = 0;
			int itemRange_S = 0;
			int itemRange_C = 0;
			int itemRange_E = 0;
			int itemRange_F = 0;
			bool focus = false;
			bool open = false;
			char objectBuf[250] = { 0 };
			enum class findState
			{
				FS_none,
				FS_highlight,
				FS_hard
			};
			findState findObject = findState::FS_none;

			NavigationTab navTab{};

			nlohmann::json toJson() const
			{
				nlohmann::json j;

				j["ps"] = packageSelected->packageName;
				j["ts"] = typeSelected;
				if (typeSelected == ObjectInfo::ObjectType::OI_Struct || typeSelected == ObjectInfo::ObjectType::OI_Class)
					j["is"] = static_cast<EngineStructs::Struct*>(itemSelected)->cppName;

				else if (typeSelected == ObjectInfo::ObjectType::OI_Function)
					j["is"] = static_cast<EngineStructs::Function*>(itemSelected)->cppName;
				else if (typeSelected == ObjectInfo::ObjectType::OI_Enum)
					j["is"] = static_cast<EngineStructs::Enum*>(itemSelected)->cppName;
				j["irs"] = itemRange_S;
				j["irc"] = itemRange_C;
				j["ire"] = itemRange_E;
				j["irf"] = itemRange_F;
				j["f"] = focus;
				j["o"] = open;
				j["ob"] = std::string(objectBuf);
				j["fo"] = findObject;
				j["nt"] = navTab.toJson();

				return j;
			}

			static PackageTab fromJson(const nlohmann::json& j)
			{
				PackageTab p;
				p.typeSelected = j["ts"];
				const std::string packagename = j["ps"];
				const std::string structname = j["is"];
				for (auto& pack : EngineCore::getPackages())
				{
					if (pack.packageName == packagename)
					{
						p.packageSelected = &pack;
						if (p.typeSelected == ObjectInfo::ObjectType::OI_Struct || p.typeSelected == ObjectInfo::ObjectType::OI_Class)
						{
							for (const auto& st : pack.combinedStructsAndClasses)
							{
								if (st->cppName == structname)
								{
									p.itemSelected = st;
									break;
								}
							}
						}
						else if (p.typeSelected == ObjectInfo::ObjectType::OI_Function)
						{
							for (const auto& fn : pack.functions)
							{
								if (fn->cppName == structname)
								{
									p.itemSelected = fn;
									break;
								}
							}
						}
						else if (p.typeSelected == ObjectInfo::ObjectType::OI_Enum)
						{
							for (auto& en : pack.enums)
							{
								if (en.cppName == structname)
								{
									p.itemSelected = &en;
									break;
								}
							}
						}

						break;
					}
				}
				p.itemRange_S = j["irs"];
				p.itemRange_C = j["irc"];
				p.itemRange_E = j["ire"];
				p.itemRange_F = j["irf"];
				p.focus = j["f"];
				p.open = j["o"];
				const std::string tmp = j["ob"];
				strcpy(p.objectBuf, tmp.c_str());
				p.findObject = j["fo"];
				p.navTab = NavigationTab::fromJson(j["nt"]);

				return p;
			}
		};

		static inline int packagePicked = 0;

		static inline bool alreadyCompleted = false;

		static inline std::vector<PackageTab> Tabs;

	public:
		static nlohmann::json getTabsToJson()
		{
			nlohmann::json j;
			for (const auto& tab : Tabs)
				j.push_back(tab.toJson());
			return j;
		}

		static void loadTabsFromJson(const nlohmann::json& j)
		{
			for (const nlohmann::json& js : j)
				Tabs.push_back(PackageTab::fromJson(js));
		}

	private:
		static void renderSubTypes(const fieldType& type, bool inChild);

		static void renderClassOrStruct(PackageTab* tab, EngineStructs::Struct& struc);

		static void renderEnum(const EngineStructs::Enum& enu);

		static void renderFunction(const EngineStructs::Function& func);

		static void setOpenTabsClosed();

		static void updateNavBar(NavigationTab& navtab, void* itemSelected, ObjectInfo::ObjectType typeSelected);

	public:
		PackageViewerWindow();

		static void renderTabs();

		static bool render();

		static void createTab(void* typeSt, ObjectInfo::ObjectType type = ObjectInfo::ObjectType::OI_Struct);

		static bool openTabFromCName(const std::string& name);

		static void topmostCallback();
	};

	class EditWindow
	{
		struct editStruc
		{
			bool bRenderEdits = false;
			EngineStructs::Member* editMember = nullptr;
			EngineStructs::Struct* editStruct = nullptr;
		};

		struct NewType
		{
			bool clickable = false;
			bool clickable1 = false;
			bool clickable2 = false;

			bool bHas1Subtype = false;
			bool bHas2Subtypes = false;

			char propertyType[40] = { 0 };
			char propertyType1[40] = { 0 };
			char propertyType2[40] = { 0 };

			char propertyName[40] = { 0 };
			char propertyName1[40] = { 0 };
			char propertyName2[40] = { 0 };

			char name[40] = { 0 };
			int bitOffset = 0;
			int offset = 0;
			int size = 0;
		};

		static bool overrideStruct(std::vector<NewType>& newTypes, char* buf);

		static void renderEditField();

		static void renderEditBit();

		static editStruc edit;

	public:
		EditWindow();

		static void pushEdit(EngineStructs::Struct* struc, EngineStructs::Member* member);

		static void renderEdits();
	};

}
