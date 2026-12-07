// Feed filter language (FeedFilter): the user/indexer-controlled filter text is compiled and
// matched against a feed item whose title and category come from the input too.
// Input: "<filter>\0<title>\0<category>".
#include "fuzz_common.h"
#include "FeedFilter.h"
#include "FeedInfo.h"
#include <memory>
#include <string>
#include <vector>

namespace
{
// Stand-in for FeedCoordinator::FilterHelper (FeedCoordinator.cpp:85-112), which every real
// FeedFilter::Match() caller installs on the item. GetRegEx() mirrors upstream's lazily-grown
// regex slots; CalcDupeStatus() reports what the daemon reports with an empty download queue
// and history (no dupe status bits set -> ""), since the harness has no queue.
class FuzzFilterHelper : public FeedFilterHelper
{
public:
	std::unique_ptr<RegEx>& GetRegEx(int id) override
	{
		m_regExes.resize(id);
		return m_regExes[id - 1];
	}
	void CalcDupeStatus(const char* title, const char* dupeKey, char* statusBuf, int bufLen) override
	{
		strncpy(statusBuf, "", bufLen);
	}
private:
	std::vector<std::unique_ptr<RegEx>> m_regExes;
};
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	std::string in(reinterpret_cast<const char*>(data), size);
	std::string parts[3];
	size_t p = 0;
	for (int i = 0; i < 3; i++)
	{
		size_t z = i < 2 ? in.find('\0', p) : std::string::npos;
		parts[i] = in.substr(p, z == std::string::npos ? std::string::npos : z - p);
		if (z == std::string::npos) { p = in.size(); } else p = z + 1;
	}
	FuzzFilterHelper filterHelper; // fresh per input: no regex state carried across inputs
	FeedItemInfo item;
	item.SetTitle(parts[1].c_str());
	item.SetFilename(parts[1].c_str());
	item.SetCategory(parts[2].c_str());
	item.SetSize(1600LL * 1024 * 1024);
	item.SetTime(1700000000);
	item.SetRageId(123456);
	item.SetSeason("02");
	item.SetEpisode("06");
	item.SetMatchStatus(FeedItemInfo::msIgnored);
	item.SetMatchRule(0);
	// Same order as FeedCoordinator::FilterFeed (FeedCoordinator.cpp:466-467).
	item.SetFeedFilterHelper(&filterHelper);
	item.BuildDupeKey(nullptr, nullptr, nullptr, nullptr);
	FeedFilter filter(parts[0].c_str());
	filter.Match(item);
	fuzz::ResetLog();
	return 0;
}
