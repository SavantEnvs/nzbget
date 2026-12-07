// Shared setup for the nzbget libFuzzer harnesses: the process globals that
// daemon/main/nzbget.cpp normally defines (copied from tests/main.cpp), initialised
// the way the upstream unit-test fixture does, plus a scratch-file helper.
#pragma once
#include "nzbget.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

#include "ServerPool.h"
#include "Log.h"
#include "Options.h"
#include "WorkState.h"
#include "ScriptConfig.h"
#include "QueueCoordinator.h"
#include "UrlCoordinator.h"
#include "DiskState.h"
#include "PrePostProcessor.h"
#include "HistoryCoordinator.h"
#include "DupeCoordinator.h"
#include "Scanner.h"
#include "FeedCoordinator.h"
#include "Service.h"
#include "Maintenance.h"
#include "ArticleWriter.h"
#include "StatMeter.h"
#include "QueueScript.h"
#include "CommandScript.h"
#include "ExtensionManager.h"
#include "SystemInfo.h"
#include "SystemHealth.h"

extern char** environ;
char* (*g_EnvironmentVariables)[];
int g_ArgumentCount;
char* (*g_Arguments)[];
Log* g_Log;
Options* g_Options;
WorkState* g_WorkState;
ServerPool* g_ServerPool;
QueueCoordinator* g_QueueCoordinator;
UrlCoordinator* g_UrlCoordinator;
StatMeter* g_StatMeter;
PrePostProcessor* g_PrePostProcessor;
HistoryCoordinator* g_HistoryCoordinator;
DupeCoordinator* g_DupeCoordinator;
DiskState* g_DiskState;
Scanner* g_Scanner;
FeedCoordinator* g_FeedCoordinator;
Maintenance* g_Maintenance;
ArticleCache* g_ArticleCache;
QueueScriptCoordinator* g_QueueScriptCoordinator;
ServiceCoordinator* g_ServiceCoordinator;
ScriptConfig* g_ScriptConfig;
CommandScriptLog* g_CommandScriptLog;
ExtensionManager::Manager* g_ExtensionManager;
System::SystemInfo* g_SystemInfo;
SystemHealth::Service* g_SystemHealth;

void Reload() {}
void ExitProc() {}

namespace fuzz
{

// Same init sequence as tests/main.cpp's InitGlobals fixture.
inline void InitGlobals()
{
	static bool done = false;
	if (done) return;
	done = true;
	static Options::CmdOptList cmdOpts;
	rapidyenc_decode_init();
	rapidyenc_crc_init();
	cmdOpts.push_back("SevenZipCmd=7z");
	cmdOpts.push_back("UnrarCmd=unrar");
	g_Log = new Log();
	g_Options = new Options(&cmdOpts, nullptr);
	g_EnvironmentVariables = (char*(*)[])environ;
	g_ArgumentCount = 0;
	g_Arguments = nullptr;
	g_WorkState = new WorkState();
	g_DiskState = new DiskState();
	g_ServerPool = new ServerPool();
	g_ServiceCoordinator = new ServiceCoordinator();
	g_Scanner = new Scanner();
	g_ExtensionManager = new ExtensionManager::Manager();
}

// Messages the parsers log accumulate in g_Log; drop them so each input starts clean.
inline void ResetLog() { g_Log->Clear(); }

// A per-process scratch directory under $TMPDIR (default /tmp).
inline const std::string& ScratchDir()
{
	static std::string dir;
	if (dir.empty())
	{
		const char* t = getenv("TMPDIR");
		std::string tmpl = std::string(t && *t ? t : "/tmp") + "/nzbget-fuzz-XXXXXX";
		char* d = mkdtemp(tmpl.data());
		if (!d) abort();
		dir = d;
	}
	return dir;
}

// Writes the input to <scratch>/<name> (overwriting it) and returns the path.
inline std::string WriteInput(const char* name, const uint8_t* data, size_t size)
{
	std::string path = ScratchDir() + "/" + name;
	FILE* f = fopen(path.c_str(), "wb");
	if (!f) abort();
	if (size && fwrite(data, 1, size, f) != size) abort();
	fclose(f);
	return path;
}

} // namespace fuzz
