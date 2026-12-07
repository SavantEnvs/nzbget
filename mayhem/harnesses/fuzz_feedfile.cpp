// RSS / newznab feed parser: FeedFile::Parse() reads a downloaded feed from disk.
#include "fuzz_common.h"
#include "FeedFile.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	std::string path = fuzz::WriteInput("feed.xml", data, size);
	{
		FeedFile file(path.c_str(), "fuzz");
		if (file.Parse())
		{
			std::unique_ptr<FeedItemList> items = file.DetachFeedItems();
		}
	}
	fuzz::ResetLog();
	return 0;
}
