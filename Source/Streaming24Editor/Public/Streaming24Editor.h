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

private:
#pragma region "Private Variables"

	FDelegateHandle EditorInitializedHandle;

#pragma endregion

#pragma region "Private Functions"

	//에디터를 켤 때마다 임시 기본값(그래픽 중간, 60fps 제한) 적용
	void ApplyStartupGraphicsDefaults(double StartupDuration);

#pragma endregion
};
