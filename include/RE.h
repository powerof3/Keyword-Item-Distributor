#pragma once

namespace RE
{
	void SanitizePath(std::string& a_string);

	RE::EffectSetting* GetCostliestMGEF(RE::TESForm* a_form);

	const TESFile* LookupModByName(std::string_view a_modName);
	FormID         LookupFormID(FormID a_rawFormID, std::string_view a_modName);
	TESForm*       LookupForm(FormID a_rawFormID, std::string_view a_modName);

	template <class T>
	T* LookupForm(FormID a_rawFormID, std::string_view a_modName)
	{
		auto form = LookupForm(a_rawFormID, a_modName);
		return form && form->Is(T::FORMTYPE) ? static_cast<T*>(form) : nullptr;
	}

	void ClearFileCache();
}
