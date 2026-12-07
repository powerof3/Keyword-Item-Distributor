#pragma once

#include "Defs.h"

namespace INI
{
	enum TYPE : std::uint32_t
	{
		kFormIDPair = 0,
		kFormID = kFormIDPair,
		kType,
		kESP = kType,
		kFilters,
		kTraits,
		kChance
	};

	struct Data
	{
		Data() = default;
		Data(std::string& a_value, std::shared_ptr<const std::string> a_path);

		// members
		DISTRIBUTION::TYPE                 type{ DISTRIBUTION::TYPE::kNone };
		RawForm                            rawForm{};
		ConfigCriteria                     criteria{};
		std::shared_ptr<const std::string> path{};
		RE::BGSKeyword*                    resolvedKeyword;
	};
	using DataVec = std::vector<Data>;

	struct LookupResult
	{
		bool HasOldConfigs();
		bool ShowOldFolderWarning() const;
		
		bool                     shouldLookupForms{ false };
		bool                     shouldLogErrors{ false };
		std::vector<std::string> oldConfigs{};
	};

	LookupResult GetConfigs();

	inline std::map<DISTRIBUTION::TYPE, DataVec> INIs{};
}
using INIDataVec = INI::DataVec;
