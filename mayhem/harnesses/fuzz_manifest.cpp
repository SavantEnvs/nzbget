// Extension manifest.json loader (ManifestFile::Load): boost.json parse + validation of
// options, commands and sections.
#include "fuzz_common.h"
#include "ManifestFile.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	fuzz::WriteInput("manifest.json", data, size);
	ManifestFile::Manifest manifest;
	(void)ManifestFile::Load(manifest, fuzz::ScratchDir().c_str());
	fuzz::ResetLog();
	return 0;
}
