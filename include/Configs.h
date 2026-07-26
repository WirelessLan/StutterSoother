#pragma once

namespace Configs
{
	extern bool PatchQueueReferenceLockScope;
	extern bool PatchF4SETaskExecutionBudget;
	extern double F4SETaskExecutionBudgetMs;

	void Load();
}
