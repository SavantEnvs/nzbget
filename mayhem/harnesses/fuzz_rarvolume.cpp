// RAR3/RAR5 volume header reader: RarVolume::Read() over a downloaded archive volume.
#include "fuzz_common.h"
#include "RarReader.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	std::string path = fuzz::WriteInput("input.rar", data, size);
	{
		RarVolume volume(path.c_str());
		if (volume.Read())
		{
			for (RarFile& f : *volume.GetFiles())
				(void)f;
		}
	}
	fuzz::ResetLog();
	return 0;
}
