#pragma once

#include <algorithm>
#include <vector>
#include <cstdint>
#include <set>

#include "Engine/Unreal/UnrealTypes.hpp"
#include "Config/Datatypes.hpp"

struct ObjectInfo
{
	enum ObjectType
	{
		OI_Struct,
		OI_Class,
		OI_Enum,
		OI_Function,
		OI_MAX
	};

	bool valid = false;

	ObjectType type;

	void* target = nullptr;
	;

	operator bool() const { return valid; }

	nlohmann::json toJson() const
	{
		nlohmann::json j;
		j["type"] = type;
		j["valid"] = valid;

		return j;
	}

	static ObjectInfo fromJson(nlohmann::json& json)
	{
		ObjectInfo j;
		j.type = json["type"];
		j.valid = json["valid"];

		return j;
	}
};

struct fieldType
{
	const ObjectInfo* info = nullptr;

	bool clickable = false;

	PropertyType propertyType = PropertyType::Unknown;

	std::string name = "";

	std::vector<fieldType> subTypes = {};

	int size = 0;

	int alignment = 0;

	fieldType() {}

	fieldType(bool clickable, PropertyType propertyType, const std::string& name)
	{
		this->clickable = clickable;
		this->propertyType = propertyType;
		this->name = name;
	}

	fieldType(bool clickable, PropertyType propertyType, const std::string& name, const std::vector<fieldType>& subTypes)
	{
		this->clickable = clickable;
		this->propertyType = propertyType;
		this->name = name;
		this->subTypes = subTypes;
	}

	std::string getTypeShort() const
	{
		std::string typest;
		if (!clickable)
			typest = "D";
		else if (name[0] == 'U' || name[0] == 'A')
			typest = "C";
		else if (name[0] == 'E')
			typest = "E";
		else
			typest = "S";

		return typest;
	}

	bool isPointer() const
	{
		return (propertyType == PropertyType::ObjectProperty || propertyType == PropertyType::ClassProperty) && clickable;
	}

	nlohmann::json jsonify() const
	{
		nlohmann::json arr = nlohmann::json::array();
		arr.push_back(name);
		arr.push_back(getTypeShort());
		arr.push_back(isPointer() ? "*" : "");
		nlohmann::json subTypeArr = nlohmann::json::array();
		for (auto& subType : subTypes)
			subTypeArr.push_back(subType.jsonify());

		arr.push_back(subTypeArr);

		return arr;
	}

	std::string stringify(bool bAddTypePrefix = true) const
	{
		auto generateValidVarName = [](const std::string& str)
		{
			if (getSize(str) != -1)
				return str;
			std::string result = "";

			for (const char c : str)
			{
				if (static_cast<int>(c) < 0 || !std::isalnum(c))
					result += '_';
				else
					result += c;
			}

			return result;
		};

		std::string typeStr = generateValidVarName(name);

		if (bAddTypePrefix && (propertyType == PropertyType::ObjectProperty || propertyType == PropertyType::ClassProperty) && (info && info->valid))
		{
			const std::string prefix = info->type == ObjectInfo::OI_Class ? "class " : "struct ";
			typeStr = prefix + typeStr;
		}

		if (subTypes.size() > 0)
		{
			typeStr += "<";

			for (int i = 0; i < subTypes.size(); i++)
			{
				typeStr += subTypes[i].stringify();

				if (i < subTypes.size() - 1)
					typeStr += ", ";
			}

			typeStr += ">";
		}
		else
		{
			if (isPointer())
			{
				typeStr += "*";
			}
		}
		return typeStr;
	}

	nlohmann::json toJson() const
	{
		nlohmann::json j;
		j["c"] = clickable;
		j["p"] = propertyType;
		j["n"] = name;
		nlohmann::json jsubTypes;
		for (const auto& subType : subTypes)
			jsubTypes.push_back(subType.toJson());
		j["s"] = jsubTypes;
		j["sz"] = size;
		j["al"] = alignment;
		return j;
	}
	static fieldType fromJson(const nlohmann::json& json)
	{
		fieldType t;
		t.clickable = json["c"];
		t.propertyType = json["p"];
		t.name = json["n"];
		for (const nlohmann::json& subType : json["s"])
			t.subTypes.push_back(fromJson(subType));
		t.size = json.value("sz", 0);
		t.alignment = json.value("al", 0);
		return t;
	}

	operator bool() const { return propertyType != PropertyType::Unknown; }
};

enum CopyStatus
{
	CS_idle,
	CS_busy,
	CS_success,
	CS_error
};

namespace EngineStructs
{
	struct Package;
	struct Struct;

	struct Member
	{
		fieldType type;
		std::string name;
		int offset = 0;
		int size = 0;
		int arrayDim = 0;
		bool missed = false;
		bool isBit = false;
		int bitOffset = 0;
		bool userEdited = false;

		operator bool() const { return size > 0; }

		bool operator==(Member obj) const { return obj.name == name && obj.offset == offset && obj.bitOffset == bitOffset; }

		nlohmann::json toJson() const
		{
			nlohmann::json j;
			j["t"] = type.toJson();
			j["n"] = name;
			j["o"] = offset;
			j["s"] = size;
			j["d"] = arrayDim;
			j["m"] = missed;
			j["i"] = isBit;
			j["b"] = bitOffset;
			j["u"] = userEdited;
			return j;
		}

		static Member fromJson(const nlohmann::json& json)
		{
			Member m;
			m.type = fieldType::fromJson(json["t"]);
			m.name = json["n"];
			m.offset = json["o"];
			m.size = json["s"];
			m.arrayDim = json["d"];
			m.missed = json["m"];
			m.isBit = json["i"];
			m.bitOffset = json["b"];
			m.userEdited = json["u"];
			return m;
		}
	};

	struct Function
	{
		Struct* owningStruct = nullptr;
		int owningVectorIndex = 0;
		uintptr_t memoryAddress;
		fieldType returnType;
		std::vector<std::tuple<fieldType, std::string, uint64_t, uint64_t>> params;
		std::string fullName;
		std::string cppName;
		std::string functionFlags;
		uint64_t binaryOffset = 0;

		nlohmann::json toJson() const
		{
			nlohmann::json j;
			j["m"] = memoryAddress;
			j["r"] = returnType.toJson();
			nlohmann::json jParams;
			for (const auto& param : params)
				jParams.push_back({ std::get<0>(param).toJson(), std::get<1>(param), std::get<2>(param), std::get<3>(param) });
			j["p"] = jParams;
			j["fn"] = fullName;
			j["c"] = cppName;
			j["ff"] = functionFlags;
			j["b"] = binaryOffset;
			return j;
		}

		static Function fromJson(const nlohmann::json& json)
		{
			Function f;
			f.memoryAddress = json["m"];
			f.returnType = fieldType::fromJson(json["r"]);
			for (const nlohmann::json& param : json["p"])
				f.params.push_back(std::tuple(fieldType::fromJson(param[0]), param[1], param[2], param[3]));
			f.fullName = json["fn"];
			f.cppName = json["c"];
			f.functionFlags = json["ff"];
			f.binaryOffset = json["b"];
			return f;
		}
	};

	struct Struct
	{
		Package* owningPackage = nullptr;
		int owningVectorIndex = 0;
		bool isClass = false;
		uintptr_t memoryAddress = 0;
		std::string fullName;
		std::string cppName;
		std::vector<std::string> superNames{};
		std::vector<Struct*> supers{};
		std::vector<Struct*> superOfOthers{};
		bool inherited = false;
		int maxSize = 0;
		bool noFixedSize = false;
		int minAlignment = 0;
		int size = 0;
		int unknownCount = 0;
		std::vector<Member> definedMembers{};
		std::vector<Member> undefinedMembers{};

		std::vector<std::pair<bool, int>> cookedMembers{};
		std::vector<Function> functions{};

		int getInheritedSize() const
		{
			if (supers.empty()) return 0;

			return supers[0]->maxSize;
		}

		Member* getMemberForIndex(int i)
		{
			const auto& m = cookedMembers[i];
			if (m.first)
				return &definedMembers[m.second];
			else
				return &undefinedMembers[m.second];
		}

		bool operator==(const Struct& st) const
		{
			return st.fullName == fullName;
		}

		nlohmann::json toJson() const
		{
			nlohmann::json j;
			j["ic"] = isClass;
			j["ma"] = memoryAddress;
			j["fn"] = fullName;
			j["c"] = cppName;
			j["spn"] = superNames;
			j["in"] = inherited;
			j["sz"] = size;
			j["msz"] = maxSize;
			j["mal"] = minAlignment;
			j["uc"] = unknownCount;
			nlohmann::json jMembers;
			for (const auto& member : definedMembers)
				jMembers.push_back(member.toJson());
			j["m"] = jMembers;
			nlohmann::json jFunctions;
			for (const auto& fn : functions)
				jFunctions.push_back(fn.toJson());
			j["f"] = jFunctions;
			return j;
		}

		static Struct fromJson(const nlohmann::json& json)
		{
			Struct s;
			s.isClass = json["ic"];
			s.memoryAddress = json["ma"];
			s.fullName = json["fn"];
			s.cppName = json["c"];
			s.superNames = json["spn"];
			s.inherited = json["in"];
			s.size = json["sz"];
			s.maxSize = json["msz"];
			s.minAlignment = json.value("mal", 0);
			s.unknownCount = json["uc"];
			for (const nlohmann::json& member : json["m"])
				s.definedMembers.push_back(Member::fromJson(member));
			for (const nlohmann::json& fn : json["f"])
				s.functions.push_back(Function::fromJson(fn));

			return s;
		}
	};

	struct Enum
	{
		Package* owningPackage = nullptr;
		int owningVectorIndex = 0;
		uintptr_t memoryAddress;
		std::string fullName;
		std::string cppName;
		std::string type;
		int size;
		std::vector<std::pair<std::string, int>> members;

		nlohmann::json toJson() const
		{
			nlohmann::json j;
			j["ma"] = memoryAddress;
			j["f"] = fullName;
			j["c"] = cppName;
			j["t"] = type;
			j["sz"] = size;
			nlohmann::json jMembers;
			for (const auto& member : members)
			{
				nlohmann::json jMember;
				jMember["f"] = member.first;
				jMember["s"] = member.second;
				jMembers.push_back(jMember);
			}
			j["m"] = jMembers;
			return j;
		}

		static Enum fromJson(const nlohmann::json& json)
		{
			Enum e;
			e.memoryAddress = json["ma"];
			e.fullName = json["f"];
			e.cppName = json["c"];
			e.type = json["t"];
			e.size = json["sz"];
			const nlohmann::json jMembers = json["m"];
			for (const nlohmann::json& member : jMembers)
				e.members.push_back(std::pair(member["f"], member["s"]));

			return e;
		}

		bool operator==(const Enum& en) const
		{
			return en.fullName == fullName;
		}
	};

	struct Package
	{
		std::string packageName;
		int index;

		std::set<Package*> dependencyPackages;

		std::vector<Struct*> combinedStructsAndClasses;
		std::vector<Struct> structs;
		std::vector<Struct> classes;
		std::vector<Enum> enums;
		std::vector<Function*> functions;

		static bool packageCompare(const Package& a, const Package& b)
		{
			if (a.packageName == "BasicType")
				return true;
			if (b.packageName == "BasicType")
				return false;

			std::string sa = a.packageName;
			std::string sb = b.packageName;
			std::ranges::transform(sa, sa.begin(),
			                       [](unsigned char c)
			                       { return std::tolower(c); });
			std::ranges::transform(sb, sb.begin(),
			                       [](unsigned char c)
			                       { return std::tolower(c); });
			return sa < sb;
		}

		bool operator==(const Package& p) const
		{
			return p.index == index;
		}

		bool operator==(const Package*& p) const
		{
			return p->index == index;
		}

		nlohmann::json toJson() const
		{
			nlohmann::json j;
			j["p"] = packageName;
			j["i"] = index;

			nlohmann::json jStructs;
			for (const auto& struc : structs)
				jStructs.push_back(struc.toJson());
			j["s"] = jStructs;

			nlohmann::json jClasses;
			for (const auto& clas : classes)
				jClasses.push_back(clas.toJson());
			j["c"] = jClasses;

			nlohmann::json jEnums;
			for (const auto& enu : enums)
				jEnums.push_back(enu.toJson());
			j["e"] = jEnums;
			return j;
		}

		static Package fromJson(const nlohmann::json& json)
		{
			Package p;
			p.packageName = json["p"];
			p.index = json["i"];
			for (const nlohmann::json& struc : json["s"])
				p.structs.push_back(Struct::fromJson(struc));
			for (const nlohmann::json& clas : json["c"])
				p.classes.push_back(Struct::fromJson(clas));
			for (const nlohmann::json& enu : json["e"])
				p.enums.push_back(Enum::fromJson(enu));

			return p;
		}
	};
};
