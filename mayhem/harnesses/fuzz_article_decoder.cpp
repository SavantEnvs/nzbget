// Streaming NNTP article decoder (network::nntp::ArticleDecoder): the first line picks the
// format with DetectFormat(), then the body is decoded through a sliding source window into a
// small dest buffer, as the async article reader does, and Finish() self-checks it.
// Byte 0: bit0 crc check, bit1 raw mode, bits 2..7 source piece size.
#include "fuzz_common.h"
#include "ArticleDecoder.h"
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

namespace nntp = network::nntp;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	if (size < 1) return -1;
	const uint8_t mode = data[0];
	const bool crc = mode & 1, raw = mode & 2;
	const size_t piece = (mode >> 2) + 1;
	std::string_view text(reinterpret_cast<const char*>(data + 1), size - 1);

	// Preamble lines are dropped until one is recognized (ArticleFormat::Unknown = preamble).
	nntp::ArticleFormat format = nntp::ArticleFormat::Unknown;
	while (!text.empty())
	{
		size_t nl = text.find('\n');
		if (nl == std::string_view::npos) break;
		format = nntp::ArticleDecoder::DetectFormat(text.substr(0, nl + 1), raw);
		if (format != nntp::ArticleFormat::Unknown) break;
		text.remove_prefix(nl + 1);
	}
	if (format == nntp::ArticleFormat::Unknown) return 0;

	nntp::ArticleDecoder decoder;
	decoder.Create(format, crc);
	std::vector<char> src(text.size() + 1);
	std::vector<char> dest(nntp::ArticleDecoder::MinBufferSize + 64);
	size_t fed = 0, end = 0;
	while (fed < text.size() || end > 0)
	{
		if (fed < text.size())
		{
			size_t take = std::min(piece, text.size() - fed);
			memcpy(src.data() + end, text.data() + fed, take);
			end += take;
			fed += take;
		}
		nntp::DecodeStep step = decoder.Decode(std::span<const char>(src.data(), end), dest);
		memmove(src.data(), src.data() + step.consumed, end - step.consumed);
		end -= step.consumed;
		if (step.complete) break;
		if (step.consumed == 0 && step.produced == 0 && fed >= text.size()) break;
	}
	(void)decoder.Finish();
	(void)decoder.Meta();
	fuzz::ResetLog();
	return 0;
}
