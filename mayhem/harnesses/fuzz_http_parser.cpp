// Incremental HTTP/1.x response parser (network::http::Parser) used for indexer / feed
// downloads. Byte 0 picks the TCP fragment size; the rest is the server's response.
#include "fuzz_common.h"
#include "daemon/network/http/Parser.h"
#include <string_view>

using namespace network;

namespace
{
struct Sink final : http::BodySink
{
	size_t total = 0;
	Result<void> OnBody(std::string_view chunk) override
	{
		total += chunk.size();
		return {};
	}
};
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	if (size < 1) return -1;
	const size_t step = data[0] + 1;
	std::string_view text(reinterpret_cast<const char*>(data + 1), size - 1);
	http::Parser parser;
	Sink sink;
	bool ok = true;
	for (size_t off = 0; off < text.size(); off += step)
	{
		if (parser.Feed(text.substr(off, step), sink).has_error()) { ok = false; break; }
	}
	if (ok) (void)parser.Finish();
	fuzz::ResetLog();
	return 0;
}
