// Web API request decoding (XmlCommand, daemon/remote/XmlRpc.cpp): the request body of an
// XML-RPC / JSON-RPC / JSON-P call, or the query of a GET call, is prepared with PrepareParams()
// and its parameters are read with NextParamAsInt/Bool/Str, as every RPC method does before it
// runs. Methods themselves need the full daemon (queue, history), so a command subclass with an
// empty Execute() is used, as upstream's tests/remote/XmlRpc.cpp does.
// Byte 0: bits 0-1 protocol (XML-RPC, JSON-RPC, JSON-P), bit 2 GET; byte 1: the param-type
// sequence (2 bits per read: int, bool, str); the rest is the request.
#include "fuzz_common.h"
#include "XmlRpc.h"
#include <vector>

namespace
{
class FuzzCommand final : public XmlCommand
{
public:
	void Execute() override {}
	void Drive(uint8_t types)
	{
		PrepareParams();
		for (int i = 0; i < 16; i++)
		{
			bool ok;
			switch ((types >> ((i % 4) * 2)) & 3)
			{
			case 0: { int v; ok = NextParamAsInt(&v); break; }
			case 1: { bool v; ok = NextParamAsBool(&v); break; }
			default: { char* v = nullptr; ok = NextParamAsStr(&v); break; }
			}
			if (!ok) break;
		}
		BuildBoolResponse(true);
	}
};
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	fuzz::InitGlobals();
	if (size < 2) return -1;
	static const XmlRpcProcessor::ERpcProtocol protos[] = {
		XmlRpcProcessor::rpXmlRpc, XmlRpcProcessor::rpJsonRpc, XmlRpcProcessor::rpJsonPRpc, XmlRpcProcessor::rpJsonRpc};
	const uint8_t mode = data[0], types = data[1];
	std::vector<char> request(data + 2, data + size);
	request.push_back('\0');
	FuzzCommand cmd;
	cmd.SetRequest(request.data());
	cmd.SetProtocol(protos[mode & 3]);
	cmd.SetHttpMethod(mode & 4 ? XmlRpcProcessor::hmGet : XmlRpcProcessor::hmPost);
	cmd.Drive(types);
	(void)cmd.GetResponse();
	fuzz::ResetLog();
	return 0;
}
