#include "Distribute.h"
#include "Settings.h"

void Distribute::AddKeywords()
{
	bool hasExclusions = ExclusiveGroups::Manager::GetSingleton()->HasExclusions();
	bool shouldEnableVerboseLogging = Settings::GetSingleton()->ShouldEnableVerboseLogging();

	ForEachDistributable([&]<typename T>(Distributable<T>& a_distributable) {
		distribute(a_distributable, hasExclusions, shouldEnableVerboseLogging);
	});

	REX::INFO("{:*^50}", "RESULT");

	ForEachDistributable([&]<typename T>(Distributable<T>& a_distributable) {
		log_keyword_count(a_distributable, shouldEnableVerboseLogging);
	});

	ForEachDistributable([]<typename T>(Distributable<T>& a_distributable) {
		if (a_distributable.GetType() != DISTRIBUTION::TYPE::kBook) {
			a_distributable.clear();
		}
	});
}
