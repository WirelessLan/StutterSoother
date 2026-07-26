#pragma once

namespace Configs
{
	extern bool PatchQueueReferenceLockScope;
	extern bool PatchF4SETaskQueue;
	extern std::size_t F4SETaskQueueCapacity;
	extern double F4SETaskQueueExecutionBudgetMs;

	void Load();
}
