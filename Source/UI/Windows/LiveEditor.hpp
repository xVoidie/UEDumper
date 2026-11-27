#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineStructs.hpp"
#include "Engine/Live/LiveMemory.hpp"
#include "Engine/Live/StrucGraph.hpp"
namespace windows
{
	class LiveEditor
	{
		static const int MAX_RECURSION_DEPTH_SAFEGUARD = 100;

		static constexpr int CONTAINER_PAGE_SIZE = 100;

		static inline bool liveEditorStarted = false;

		enum EditorTabType
		{
			TabTypeAddress,
			TabTypeOffset,
			TabTypeAdvanced
		};

		struct EditorTab
		{
			EditorTabType type;
			bool found = false;
			std::string name;
			uint64_t address = 0;
			std::string origin = "";
			EngineStructs::Struct* struc;
			bool isClass = false;
		};

		static inline bool guessSuperClass = true;

		static inline std::unordered_map<uint64_t, std::string> realSuperClassCache{};

		static inline std::unordered_map<std::string, int> containerPages{};

		static inline bool bRenderAddInspector = false;
		static inline bool bRenderSearchBox = false;
		static inline bool bRenderSearchResults = false;

		static inline int tabPicked = 0;

		static inline char addAddressAddressValue[20] = { 0 };
		static inline char addAddressNameValue[40] = { 0 };

		static inline std::vector<EditorTab> tabs{};

		static inline char searchText[512] = { 0 };
		static inline std::string previousSearchText = "0xDEADBEEF";
		static inline int searchResultPicked = 0;
		static inline std::string searchResultMember;
		static inline std::vector<Node> searchResults;
		static inline bool bFindingPaths = false;
		static inline bool bDisplayPaths = false;
		static inline std::vector<std::vector<NodeAndMember>> discoveredPaths;

		static void populateStrucGraph(EngineStructs::Struct* struc);
		static void populateStrucGraph(EngineStructs::Struct* struc, EngineStructs::Struct* parent);

		static void renderAddAddress();

		static void renderAddOffset();

		static void renderAddInspector();

		static std::string appendSecret(const std::string& secret, const std::string& newName, int offset);
		static std::string typeLabel(const fieldType& type);
		static void drawMemberLabel(const EngineStructs::Member& member);
		static int drawPageSelector(const std::string& id, int pageCount);
		static void drawReadWriteableField(LiveMemory::MemoryBlock* block, const int offset, const int bitOffset, bool isBit, const fieldType& type, const std::string& secret);
		static void drawMemberArrayProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset, uint64_t parentAddr, int depth);
		static void drawStaticArrayProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset, int depth);
		static void drawMemberSparseProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset, int depth);
		static void drawStringProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, int innerOffset);
		static void drawTextProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, int innerOffset);
		static void drawUtf16Text(uint64_t address, int length);
		static void drawWeakObjectProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, int innerOffset);
		static void drawStructProperty(const EngineStructs::Struct* struc, const std::string& name, LiveMemory::MemoryBlock* block, const std::string& secret, int offset, int depth);
		static void drawNonclickableMember(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, int innerOffset, const std::string& secret, bool simple = false);
		static void drawMemberObjectProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset, uint64_t parentAddr, int depth);
		static void drawEnumProperty(const EngineStructs::Member& member, const EngineStructs::Enum* subEnum, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset);
		static void drawMember(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset, int depth);
		static void drawMembers(const EngineStructs::Struct* struc, uint64_t address, const std::string& secret, int innerOffset = 0, int depth = 0);
		static void renderStruct(const EngineStructs::Struct* struc, uint64_t address, const std::string& name, const std::string& secret, const std::string& origin = "", int depth = 0);
		static bool isValidStructName(uint64_t classPointer, const std::string& CName, EngineStructs::Struct*& outStruct, bool lookForBest = false);
		static bool isValidEnumName(const std::string& CName, EngineStructs::Enum*& enu);

		static void renderSearchBox();
		static void renderSearchResults();

		static void performSearch();
		static void performSearch(const std::string& searchString);

	public:
		LiveEditor();

		static void renderLiveEditor();

		static bool LiveEditorStarted();

		static bool renderLaunchPopup();

		static bool renderQuitPopup();

		static void renderEditPopUp();

		static void topmostCallback();

		static std::string convertToLowercase(const std::string& str);
	};
}
