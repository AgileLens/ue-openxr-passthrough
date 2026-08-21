// Copyright Agile Lens. All Rights Reserved.

#include "OpenXRPassthroughBPLibrary.h"
#include "OpenXRPassthrough.h"
#include "Modules/ModuleManager.h"

static FOpenXRPassthroughModule* GetPassthroughModule()
{
	if (FModuleManager::Get().IsModuleLoaded("OpenXRPassthrough"))
	{
		return &FModuleManager::GetModuleChecked<FOpenXRPassthroughModule>("OpenXRPassthrough");
	}
	return nullptr;
}

void UOpenXRPassthroughBPLibrary::SetPassthroughEnabled(bool bEnable)
{
	if (FOpenXRPassthroughModule* Module = GetPassthroughModule())
	{
		Module->SetPassthroughEnabled(bEnable);
	}
}

bool UOpenXRPassthroughBPLibrary::IsPassthroughEnabled()
{
	const FOpenXRPassthroughModule* Module = GetPassthroughModule();
	return Module && Module->IsPassthroughEnabled();
}

bool UOpenXRPassthroughBPLibrary::IsPassthroughAvailable()
{
	const FOpenXRPassthroughModule* Module = GetPassthroughModule();
	return Module && Module->IsPassthroughAvailable();
}
