#include "Apps/Desktop/Windows/EngineConfigDialog.hpp"

#include "Apps/Desktop/Session.hpp"
#include "Apps/Desktop/State.hpp"
#include "Core/System/BytePattern.hpp"

#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/StringUtilities.h>

#include <charconv>
#include <format>
#include <optional>

namespace
{
	std::vector<Rml::String> versionNames;
	Rml::String versionName;
	Rml::String gObjectsText;
	Rml::String gNamesText;
	Rml::String gWorldText;
	Rml::String decryptionScriptText;
	bool detectObjectArray = true;
	bool detectNamePool = true;
	bool casePreservingName = false;
	bool outlineNumber = false;
	Rml::String errorText;

	Rml::String OffsetText(const OffsetLocation* offset)
	{
		if (!offset)
			return {};

		if (!offset->signature.empty())
			return offset->signature;

		return offset->rva ? std::format("0x{:X}", offset->rva) : Rml::String();
	}

	std::optional<OffsetLocation> ParseOffset(const std::string& name, const Rml::String& text, std::string& error)
	{
		const auto trimmed = Rml::StringUtilities::StripWhitespace(text);

		OffsetLocation offset;
		offset.name = name;

		const bool isSignature = trimmed.find_first_of(" ?") != Rml::String::npos;

		if (isSignature)
		{
			const auto pattern = BytePattern::Parse(trimmed);

			if (!pattern)
			{
				error = name + " isn't a valid byte signature.";
				return std::nullopt;
			}

			offset.signature = pattern->ToString();
			return offset;
		}

		std::string_view digits = trimmed;

		if (digits.starts_with("0x") || digits.starts_with("0X"))
			digits.remove_prefix(2);

		const auto [end, parseError] = std::from_chars(digits.data(), digits.data() + digits.size(), offset.rva, 16);

		if (digits.empty() || parseError != std::errc() || end != digits.data() + digits.size())
		{
			error = name + " has to be a hexadecimal RVA or a byte signature.";
			return std::nullopt;
		}

		return offset;
	}

	bool Apply()
	{
		auto& config = Session::Config();

		const auto version = ParseEngineVersion(versionName);

		if (!version)
		{
			errorText = "Pick an engine version.";
			return false;
		}

		std::vector<OffsetLocation> offsets;
		std::string error;

		for (const auto& [name, text, required] : { std::tuple{ "GObjects", gObjectsText, true }, std::tuple{ "GNames", gNamesText, true }, std::tuple{ "GWorld", gWorldText, false } })
		{
			if (Rml::StringUtilities::StripWhitespace(text).empty())
			{
				if (!required)
					continue;

				errorText = std::string(name) + " is required.";
				return false;
			}

			auto offset = ParseOffset(name, text, error);

			if (!offset)
			{
				errorText = error;
				return false;
			}

			offsets.push_back(std::move(*offset));
		}

		if (*version != config.version)
		{
			auto defaults = EngineConfig::Default(*version);
			defaults.memberOffsetOverrides = std::move(config.memberOffsetOverrides);
			config = std::move(defaults);
		}

		for (const auto& existing : config.offsets)
		{
			const bool isEdited = existing.name == "GObjects" || existing.name == "GNames" || existing.name == "GWorld";

			if (!isEdited)
				offsets.push_back(existing);
		}

		config.offsets = std::move(offsets);
		config.decryptionScript = Rml::StringUtilities::StripWhitespace(decryptionScriptText);
		config.detectObjectArray = detectObjectArray;
		config.detectNamePool = detectNamePool;
		config.features.casePreservingName = casePreservingName;
		config.features.outlineNumber = outlineNumber;
		config.namePool = NamePoolLayout::Default(config.version, casePreservingName);

		return Session::SaveConfig();
	}

	void ConfigAction(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList& arguments)
	{
		if (arguments.empty() || arguments[0].Get<Rml::String>() != "save")
			return;

		errorText.clear();

		if (!Apply())
		{
			if (errorText.empty())
				errorText = "Couldn't write " + Session::ConfigPath().string();

			model.DirtyVariable("config_error");
			return;
		}

		State::CloseDialog();
		State::ShowToast("Saved " + Session::ConfigPath().filename().string());

		model.DirtyAllVariables();
	}
}

void EngineConfigDialog::Bind(Rml::DataModelConstructor& constructor)
{
	for (int index = static_cast<int>(EngineVersion::UE4_00); index <= static_cast<int>(EngineVersion::UE5_09); index++)
		versionNames.emplace_back(EngineVersionName(static_cast<EngineVersion>(index)));

	constructor.Bind("config_versions", &versionNames);
	constructor.Bind("config_version", &versionName);
	constructor.Bind("config_gobjects", &gObjectsText);
	constructor.Bind("config_gnames", &gNamesText);
	constructor.Bind("config_gworld", &gWorldText);
	constructor.Bind("config_decryption_script", &decryptionScriptText);
	constructor.Bind("config_detect_objects", &detectObjectArray);
	constructor.Bind("config_detect_names", &detectNamePool);
	constructor.Bind("config_case_preserving", &casePreservingName);
	constructor.Bind("config_outline_number", &outlineNumber);
	constructor.Bind("config_error", &errorText);

	constructor.BindFunc("config_path", [](Rml::Variant& value)
	                     { value = State::DisplayPath(Session::ConfigPath()); });

	constructor.BindFunc("config_ready", [](Rml::Variant& value)
	                     { value = Session::IsConfigReady(); });

	constructor.BindFunc("config_file", [](Rml::Variant& value)
	                     { value = Session::ConfigPath().filename().string(); });

	constructor.BindFunc("config_gobjects_text", [](Rml::Variant& value)
	                     { value = OffsetText(Session::Config().FindOffset("GObjects")); });

	constructor.BindFunc("config_gnames_text", [](Rml::Variant& value)
	                     { value = OffsetText(Session::Config().FindOffset("GNames")); });

	constructor.BindEventCallback("engine_config", &ConfigAction);
}

void EngineConfigDialog::Open()
{
	const auto& config = Session::Config();

	versionName = std::string(EngineVersionName(config.version));
	gObjectsText = OffsetText(config.FindOffset("GObjects"));
	gNamesText = OffsetText(config.FindOffset("GNames"));
	gWorldText = OffsetText(config.FindOffset("GWorld"));
	decryptionScriptText = config.decryptionScript;
	detectObjectArray = config.detectObjectArray;
	detectNamePool = config.detectNamePool;
	casePreservingName = config.features.casePreservingName;
	outlineNumber = config.features.outlineNumber;
	errorText.clear();

	State::Model().DirtyAllVariables();
	State::OpenDialog("engine-config");
}
