// Legacy NNTP article decoder (yEnc / UU / raw): the article body is fed line by line
// to Decoder::DecodeBuffer() as ArticleDownloader does, then Check() validates it.
// Byte 0 selects crc-check and raw mode.
#include "fuzz_common.h"
#include "Decoder.h"
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	if (size < 1) return -1;
	const uint8_t mode = data[0];
	data++; size--;

	Decoder decoder;
	decoder.Clear();
	decoder.SetCrcCheck(mode & 1);
	decoder.SetRawMode(mode & 2);

	size_t pos = 0;
	while (pos < size)
	{
		size_t end = pos;
		while (end < size && data[end] != '\n') end++;
		if (end < size) end++; // include '\n'
		std::vector<char> line(data + pos, data + end);
		line.push_back('\0');
		decoder.DecodeBuffer(line.data(), (int)(end - pos));
		pos = end;
	}
	(void)decoder.Check();
	fuzz::ResetLog();
	return 0;
}
