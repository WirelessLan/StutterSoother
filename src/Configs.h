#pragma once

namespace Configs
{
	extern bool PatchQueueReferenceLockScope;
	extern bool PatchF4SETaskExecutionBudget;
	extern std::int64_t F4SETaskExecutionBudget;

	void Load();
}
