#include "LookupConfigs.h"
#include "ExclusiveGroups.h"

namespace INI
{
	Data::Data(std::string& a_value, std::shared_ptr<const std::string> a_path) :
		path(std::move(a_path)),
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
		std::string_view typeStr{};

		if (kType < size) {
			if (typeStr = sections[kType]; !typeStr.empty()) {
				type = DISTRIBUTION::GetType(typeStr);
			}
		}

		if (type == DISTRIBUTION::TYPE::kNone) {
			const auto keywordStr = kFormID < size ? std::string_view{ sections[kFormID] } : std::string_view{};
			if (typeStr.empty()) {
				REX::WARN("\t\t[{}] {} FAIL - missing type", *path, keywordStr);
			} else {
				REX::WARN("\t\t[{}] {} FAIL - invalid type ({})", *path, keywordStr, typeStr);
			}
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

	LookupResult GetConfigs()
	{
		REX::INFO("{:*^50}", "INI");

		LookupResult             result{};
		std::vector<std::string> configs = distribution::get_configs(R"(Data\KeywordItemDistributor)", "_KID"sv);

		if (configs.empty()) {
			if (result.HasOldConfigs()) {
				return result;
			}

			REX::WARN("No .ini files with _KID suffix were found in Data\\KeywordItemDistributor folder, aborting...");
			return result;
		}

		REX::INFO("{} matching inis found...", configs.size());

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
			const auto sharedPath = std::make_shared<const std::string>(path);

			if (const auto values = ini.GetSection(""); values) {
				for (auto& [key, entry] : *values) {
					try {
						std::string entryStr{ entry };

						if (ExclusiveGroups::INI::TryParse(key.pItem, entryStr, path)) {
							continue;
						}

						Data data(entryStr, sharedPath);
						if (data.type == DISTRIBUTION::TYPE::kNone) {
							continue;
						}

						INIs[data.type].emplace_back(std::move(data));

					} catch (...) {
						REX::ERROR("\t\tFailed to parse entry [Keyword = {}]", entry);
						result.shouldLogErrors = true;
					}
				}
			}
		}

		result.shouldLookupForms = true;
		return result;
	}

	bool LookupResult::HasOldConfigs()
	{
		oldConfigs = distribution::get_configs(R"(Data\)", "_KID");
		
		if (oldConfigs.empty()) {
			return false;
		}

		REX::WARN("Keyword Item Distributor: {} _KID INI(s) in Data not loaded. Move them to Data\\KeywordItemDistributor", oldConfigs.size());
		for (const auto& config : oldConfigs) {
			REX::WARN("\t{}", config);
		}
		REX::WARN("Distribution will be skipped");

		return true;
	}

	bool LookupResult::ShowOldFolderWarning() const
	{
		if (!oldConfigs.empty()) {
			SKSE::GetTaskInterface()->AddTask([this]() {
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
					"Keyword Item Distributor\n\n"
					"Found {} _KID.ini config(s) in the Data folder. Keyword Item Distributor {} only loads configs from Data\\KeywordItemDistributor.\n\n"
					"Move them to Data\\KeywordItemDistributor, or install powerofthree's Config Updater (MO2 plugin or Vortex extension) to move them automatically.",
					count, Version::NAME);

				RE::BSString               gameMessage{ message };
				RE::BSTArray<RE::BSString> buttons{ *"sOk"_gs, *"sExitGameAffirm"_gs };

				const RE::BSTSmartPointer<RE::IMessageBoxCallback> callback{ RE::make_smart<ResultCallback>() };
				RE::MessageBoxMenu::Create(gameMessage, callback, 0, RE::WARNING_TYPES::kInGameMessage, RE::UI_DEPTH_PRIORITY::kMessage, buttons);
			});

			return true;
		}

		return false;
	}
}
