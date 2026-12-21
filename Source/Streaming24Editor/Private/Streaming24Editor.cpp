#include "Streaming24Editor.h"
#include "Modules/ModuleManager.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreaming24Editor, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreaming24Editor, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void FStreaming24EditorModule::StartupModule()
{
}

void FStreaming24EditorModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FStreaming24EditorModule, Streaming24Editor)
