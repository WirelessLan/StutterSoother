#include "Configs.h"

#include <Windows.h>

namespace Configs
{
	bool PatchQueueReferenceLockScope = true;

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
	}
}
