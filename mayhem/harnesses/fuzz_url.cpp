// URL parser + redirect resolution (network::ParseUrl / ResolveUrl) used for feed URLs and
// HTTP Location headers. Input: "<base>\n<reference>".
#include "fuzz_common.h"
#include "Url.h"
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	std::string_view text(reinterpret_cast<const char*>(data), size);
	size_t nl = text.find('\n');
	std::string_view base = text.substr(0, nl);
	std::string_view ref = nl == std::string_view::npos ? std::string_view() : text.substr(nl + 1);
	auto parsed = network::ParseUrl(base);
	if (parsed.has_value())
	{
		(void)parsed.value().HostHeader();
		auto resolved = network::ResolveUrl(parsed.value(), ref);
		if (resolved.has_value()) (void)resolved.value().HostHeader();
	}
	return 0;
}
