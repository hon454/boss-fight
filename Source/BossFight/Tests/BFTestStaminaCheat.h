#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"

class FBFScopedStaminaCostWaive
{
public:
	explicit FBFScopedStaminaCostWaive(int32 Value)
		: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("bf.Cheat.WaiveStaminaCost")))
	{
		if (Variable)
		{
			Previous = Variable->GetInt();
			Variable->Set(Value, ECVF_SetByConsole);
		}
	}

	~FBFScopedStaminaCostWaive()
	{
		if (Variable)
		{
			Variable->Set(Previous, ECVF_SetByConsole);
		}
	}

	FBFScopedStaminaCostWaive(const FBFScopedStaminaCostWaive&) = delete;
	FBFScopedStaminaCostWaive& operator=(const FBFScopedStaminaCostWaive&) = delete;

	bool IsFound() const { return Variable != nullptr; }

private:
	IConsoleVariable* Variable = nullptr;
	int32 Previous = -1;
};

#endif
