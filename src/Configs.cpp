#include "Configs.h"

#include <Windows.h>

namespace Configs
{
	bool PatchQueueReferenceLockScope = true;
	bool PatchF4SETaskQueue = true;
	std::size_t F4SETaskQueueCapacity = 65536;
	double F4SETaskQueueExecutionBudgetMs = 0.5;

	namespace
	{
		std::string GetINIOption(const char* section, const char* key)
		{
			static const std::string& configPath = "Data\\F4SE\\Plugins\\" + std::string(Version::PROJECT) + ".ini";
			char resultBuf[256]{};
			GetPrivateProfileStringA(section, key, NULL, resultBuf, sizeof(resultBuf), configPath.c_str());
			return resultBuf;
		}
	}

	void Load()
	{
		static bool loaded = false;
		if (loaded)
		{
			return;
		}
		loaded = true;

		std::string value;

		value = GetINIOption("Settings", "bPatchQueueReferenceLockScope");
		if (!value.empty())
		{
			try
			{
				PatchQueueReferenceLockScope = std::stoul(value) == 1;
			}
			catch (...) {}
		}
		logger::info("bPatchQueueReferenceLockScope: {}", PatchQueueReferenceLockScope);

		value = GetINIOption("Settings", "bPatchF4SETaskQueue");
		if (!value.empty())
		{
			try
			{
				PatchF4SETaskQueue = std::stoul(value) == 1;
			} catch (...) {}
		}
		logger::info("bPatchF4SETaskQueue: {}", PatchF4SETaskQueue);

		value = GetINIOption("Settings", "uF4SETaskQueueCapacity");
		if (!value.empty())
		{
			try
			{
				const auto capacity = std::stoull(value);
				if (capacity == 0)
				{
					logger::warn("uF4SETaskQueueCapacity must be greater than zero");
				}
				else
				{
					F4SETaskQueueCapacity = static_cast<std::size_t>(capacity);
				}
			}
			catch (...) {}
		}
		logger::info("uF4SETaskQueueCapacity: {}", F4SETaskQueueCapacity);

		value = GetINIOption("Settings", "fF4SETaskQueueExecutionBudgetMS");
		if (!value.empty())
		{
			try
			{
				F4SETaskQueueExecutionBudgetMs = std::stod(value);
			} catch (...) {}
		}
		logger::info("fF4SETaskQueueExecutionBudgetMS: {}", F4SETaskQueueExecutionBudgetMs);
	}
}
