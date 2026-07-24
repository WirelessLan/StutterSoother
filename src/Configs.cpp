#include "Configs.h"

#include <Windows.h>

namespace Configs
{
	bool PatchQueueReferenceLockScope = true;
	bool PatchF4SETaskExecutionBudget = true;
	std::int64_t F4SETaskExecutionBudget = 5000;

	namespace
	{
		std::string GetINIOption(const char* section, const char* key)
		{
			std::string result;
			char resultBuf[256]{};

			static const std::string& configPath = "Data\\F4SE\\Plugins\\" + std::string(Version::PROJECT) + ".ini";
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

		value = GetINIOption("Settings", "bPatchF4SETaskExecutionBudget");
		if (!value.empty())
		{
			try
			{
				PatchF4SETaskExecutionBudget = std::stoul(value) == 1;
			} catch (...) {}
		}
		logger::info("bPatchF4SETaskExecutionBudget: {}", PatchF4SETaskExecutionBudget);

		value = GetINIOption("Settings", "iF4SETaskExecutionBudget");
		if (!value.empty())
		{
			try
			{
				F4SETaskExecutionBudget = std::stoll(value);
			} catch (...) {}
		}
		logger::info("iF4SETaskExecutionBudget: {}", F4SETaskExecutionBudget);
	}
}
