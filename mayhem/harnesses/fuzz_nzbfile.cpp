// NZB (XML) file parser: NzbFile::Parse() reads a .nzb from disk, as the queue does for
// every NZB the user or an indexer hands it.
#include "fuzz_common.h"
#include "NzbFile.h"
#include "DownloadInfo.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	std::string path = fuzz::WriteInput("input.nzb", data, size);
	{
		NzbFile nzb(path.c_str(), "");
		if (nzb.Parse())
		{
			std::unique_ptr<NzbInfo> info = nzb.DetachNzbInfo();
			(void)nzb.GetCategoryFromFile();
		}
	}
	fuzz::ResetLog();
	return 0;
}
