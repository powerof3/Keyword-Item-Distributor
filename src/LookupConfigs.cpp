#include "LookupConfigs.h"
#include "ExclusiveGroups.h"

namespace INI
{
	Data::Data(std::string& a_value, const std::string& a_path) :
		path(a_path),
		resolvedKeyword(nullptr)
	{
#ifdef SKYRIMVR
		// swap dawnguard and dragonborn forms
		// VR apparently does not load masters in order so the lookup fails
		static const boost::regex re_dawnguard(R"((0x0*2)([0-9a-f]{6}))", boost::regex_constants::optimize | boost::regex::icase);
		a_value = regex_replace(a_value, re_dawnguard, "0x$2~Dawnguard.esm");

		static const boost::regex re_dragonborn(R"((0x0*4)([0-9a-f]{6}))", boost::regex_constants::optimize | boost::regex::icase);
		a_value = regex_replace(a_value, re_dragonborn, "0x$2~Dragonborn.esm");
#endif

		const auto sections = STR::SPLIT(a_value, "|");
		const auto size = sections.size();

		//TYPE
		if (kType < size) {
			if (const auto& typeStr = sections[kType]; !typeStr.empty()) {
				type = DISTRIBUTION::GetType(typeStr);
			}
		}

		if (type == DISTRIBUTION::TYPE::kNone) {
			return;
		}

		//[FORMID/ESP] / string
		if (kFormID < size) {
			rawForm = RawForm(sections[kFormID]);
		}

		//FILTERS
		if (kFilters < size) {
			if (const auto& filters = sections[kFilters]; distribution::is_valid_entry(filters)) {
				criteria.filters = ConfigFilterSet(sections[kFilters]);
			}
		}

		//TRAITS
		if (kTraits < size) {
			if (const auto& traits = sections[kTraits]; distribution::is_valid_entry(traits)) {
				criteria.traits = Traits::Create(type, traits);
			}
		}

		//CHANCE
		if (INI::kChance < size) {
			if (const auto& chanceStr = sections[kChance]; distribution::is_valid_entry(chanceStr)) {
				criteria.chance.value = STR::TO_NUM<float>(chanceStr);
			}
		}
	}

	std::pair<bool, bool> GetConfigs()
	{
		REX::INFO("{:*^50}", "INI");

		std::vector<std::string> configs = distribution::get_configs(R"(Data\KeywordItemDistributor)", "_KID"sv);

		if (configs.empty()) {
			if (ShowOldFolderWarning("Keyword Item Distributor", "KeywordItemDistributor", "_KID")) {
				return { false, false };
			}
			
			REX::WARN("No .ini files with _KID suffix were found within the Data folder, aborting...");
			return { false, false };
		}

		REX::INFO("{} matching inis found", configs.size());

		std::ranges::sort(configs);

		bool shouldLogErrors{ false };

		for (auto& path : configs) {
			REX::INFO("\tINI : {}", path);

			CSimpleIniA ini;
			ini.SetUnicode();
			ini.SetMultiKey();

			if (const auto rc = ini.LoadFile(path.c_str()); rc < 0) {
				REX::ERROR("\t\tcouldn't read INI");
				continue;
			}

			STR::REPLACE_FIRST_INSTANCE(path, "Data\\KeywordItemDistributor\\", "");

			if (const auto values = ini.GetSection(""); values) {
				for (auto& [key, entry] : *values) {
					try {
						std::string entryStr{ entry };

						if (ExclusiveGroups::INI::TryParse(key.pItem, entryStr, path)) {
							continue;
						}

						Data data(entryStr, path);
						if (data.type == DISTRIBUTION::TYPE::kNone) {
							continue;
						}

						INIs[data.type].emplace_back(std::move(data));

					} catch (...) {
						REX::ERROR("\t\tFailed to parse entry [Keyword = {}]", entry);
						shouldLogErrors = true;
					}
				}
			}
		}

		return { true, shouldLogErrors };
	}

	bool ShowOldFolderWarning(std::string_view a_mod, std::string_view a_folder, std::string_view a_suffix)
	{
		auto oldConfigs = distribution::get_configs(R"(Data\)", a_suffix);
		if (!oldConfigs.empty()) {
			class ResultCallback : public RE::IMessageBoxCallback
			{
			public:
				void operator()(std::uint8_t a_button) override
				{
					if (a_button == 1) {
						REX::W32::TerminateProcess(REX::W32::GetCurrentProcess(), EXIT_FAILURE);  // Main->quitGame has a weird delay
					}
				}
			};

			const auto count = oldConfigs.size();
			auto       message = std::format(
				"{}\n\n"
				"Found {} {} INI(s) in Data folder. These configs are no longer loaded by {} {}.\n\n"
				"Move them to Data\\{}, or run powerofthree's Config Updater (MO2 plugin or Vortex extension) to update them automatically.",
				a_mod, count, a_suffix, a_mod, Version::NAME, a_folder);

			REX::WARN("{}: {} {} INI(s) in Data not loaded. Move them to Data\\{}:", a_mod, count, a_suffix, a_folder);
			for (const auto& config : oldConfigs) {
				REX::WARN("\t{}", config);
			}

			RE::BSString               gameMessage{ message };
			RE::BSTArray<RE::BSString> buttons{ *"sOk"_gs, *"sExitGameAffirm"_gs };

			const RE::BSTSmartPointer<RE::IMessageBoxCallback> callback{ RE::make_smart<ResultCallback>() };
			RE::MessageBoxMenu::Create(gameMessage, callback, 0, RE::WARNING_TYPES::kInGameMessage, RE::UI_DEPTH_PRIORITY::kMessage, buttons);

			return true;
		}

		return false;
	}
}
