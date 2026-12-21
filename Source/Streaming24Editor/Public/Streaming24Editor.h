#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

//MCP 툴세트(ap_toolset)용 에디터 스크립트 라이브러리를 담는 에디터 전용 모듈
class FStreaming24EditorModule : public IModuleInterface
{
public:
#pragma region "Public Functions"

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

#pragma endregion
};
