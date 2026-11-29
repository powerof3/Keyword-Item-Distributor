#include "KeywordData.h"

namespace Keyword
{
	Data::Data(RE::BGSKeyword* a_keyword, DistributableCriteria a_criteria) :
		keyword(a_keyword)
	{
		filters.push_back(std::move(a_criteria));
	}

	bool Data::operator==(const Data& a_rhs) const
	{
		if (!keyword || !a_rhs.keyword) {
			return false;
		}
		return keyword->GetFormID() == a_rhs.keyword->GetFormID();
	}
}
