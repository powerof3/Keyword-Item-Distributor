#include "LookupForms.h"

#include "KeywordData.h"
#include "KeywordDependencies.h"
#include "LookupConfigs.h"

namespace Forms
{
	using namespace Keyword;

	void CreateKeywords()
	{	
		for (auto& [type, dataVec] : INI::INIs) {
			if (dataVec.empty()) {
				continue;
			}		
			REX::INFO("\t{}", DISTRIBUTION::GetType(type));
			for (auto& iniData : dataVec) {
				RE::BGSKeyword* keyword = iniData.rawForm.to_keyword();
				if (!keyword) {
					buffered_logger::error("\t\t[{}] {} FAIL - keyword doesn't exist", *iniData.path, iniData.rawForm.to_string());
					continue;
				}
				if (keyword->formEditorID.empty()) {
					buffered_logger::error("\t\t[{}] {} FAIL - keyword editorID is empty!", *iniData.path, iniData.rawForm.to_string());
					continue;
				}
				iniData.resolvedKeyword = keyword;
			}
		}

		Dependencies::InitGlobalKeywordMap();
	}

	bool LookupForms()
	{
		REX::INFO("{:*^50}", "LOOKUP");

		REX::INFO("Keywords");
		
		CreateKeywords();

		REX::INFO("Filters");

		ForEachDistributable([&]<typename T>(Distributable<T>& a_distributable) {
			a_distributable.LookupForms();
		});

		RE::ClearFileCache();

		REX::INFO("Resolution");

		bool empty = true;
		ForEachDistributable([&]<typename T>(Distributable<T>& a_distributable) {
			if (!a_distributable) {
				return;
			}
			REX::INFO("\t{}", a_distributable.GetTypeString());
			Dependencies::ResolveKeywords(a_distributable);
			if (!a_distributable.empty()) {
				empty = false;
			}
		});

		return !empty;
	}

	void LogFormLookup()
	{
		REX::INFO("{:*^50}", "PROCESSING");

		ForEachDistributable([]<typename T>(const Distributable<T>& a_distributable) {
			const auto type = a_distributable.GetType();
			if (const auto& rawKeywords = INI::INIs[type]; !rawKeywords.empty()) {
				IStringSet uniqueRawKeywords;
				uniqueRawKeywords.reserve(rawKeywords.size());
				for (const auto& iniData : rawKeywords) {
					uniqueRawKeywords.emplace(iniData.rawForm.to_string());
				}
				REX::INFO("Adding {}/{} unique keywords to {} ({} total entries)", a_distributable.size(), uniqueRawKeywords.size(), DISTRIBUTION::form_strings[type], rawKeywords.size());
			}
		});

		// clear raw configs
		INI::INIs.clear();

		// clear dependencies map
		free_container(allKeywords);

		filter::skipLog.clear();
		filter::skipLog.shrink_to_fit();

		// Clear logger's buffer to free some memory :)
		buffered_logger::clear();
	}
}
