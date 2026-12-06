#include "RE.h"

namespace RE
{
	void SanitizePath(std::string& a_string)
	{
		a_string = STR::TO_LOWER(a_string);

		if (!a_string.contains('/') && !a_string.contains("\\\\") && !a_string.starts_with('\\') && !a_string.contains("meshes\\")) {
			return;
		}
		
		static const boost::regex slashPattern(R"(/+|\\+)");
		static const boost::regex leadingSlashPattern(R"(^\\+)");
		static const boost::regex meshesPattern(R"(.*?[^\s]meshes\\|^meshes\\)");

		a_string = boost::regex_replace(a_string, slashPattern, R"(\)");
		a_string = boost::regex_replace(a_string, leadingSlashPattern, "");
		a_string = boost::regex_replace(a_string, meshesPattern, "");
	}

	EffectSetting* GetCostliestMGEF(TESForm* a_form)
	{
		if (a_form) {
			if (const auto magicItem = a_form->As<MagicItem>()) {
				auto effect = magicItem->GetCostliestEffectItem();
				if (const auto mgef = effect ? effect->baseEffect : nullptr) {
					return mgef;
				}
			}
		}
		return nullptr;
	}

	inline static StringMap<const TESFile*> fileCache;

	const TESFile* LookupModByName(std::string_view a_modName)
	{
		auto [it, result] = fileCache.try_emplace(a_modName, nullptr);
		if (result) {
			it->second = TESDataHandler::GetSingleton()->LookupModByName(a_modName);
		}
		return it->second;
	}

	FormID LookupFormID(FormID a_rawFormID, std::string_view a_modName)
	{
		const auto file = LookupModByName(a_modName);
		if (!file || file->compileIndex == 0xFF) {
			return 0;
		}

		FormID formID = file->compileIndex << (3 * 8);
		formID += file->smallFileCompileIndex << ((1 * 8) + 4);
		formID += a_rawFormID & (file->IsLight() ? 0xFFF : 0xFFFFFF);

		return formID;
	}

	TESForm* LookupForm(FormID a_rawFormID, std::string_view a_modName)
	{
		return TESForm::LookupByID(LookupFormID(a_rawFormID, a_modName));
	}

	void ClearFileCache()
	{
		free_container(fileCache);
	}
}
