#include "Hooks.h"

#include "xbyak/xbyak.h"

#include "Configs.h"

namespace Hooks
{
	class QueueReferenceLockScopePatch
	{
	public:
		static void Install()
		{
			REL::Relocation<std::uintptr_t> target{ REL::Offset(0xE414C) };

			struct Tramp : Xbyak::CodeGenerator
			{
				Tramp(std::uintptr_t ret, std::uintptr_t queueMeAddr, std::uintptr_t unlockWriteAddr)
				{
					Xbyak::Label queueMeLabel;
					Xbyak::Label unlockWriteLabel;

					test(rsi, rsi);
					je("SKIP_UNLOCK");

					sub(rsp, 0x20);
					mov(rcx, rsi);
					call(ptr[rip + unlockWriteLabel]);
					add(rsp, 0x20);

					xor_(rsi, rsi);

					L("SKIP_UNLOCK");

					sub(rsp, 0x20);
					mov(rcx, rbx);
					call(ptr[rip + queueMeLabel]);
					add(rsp, 0x20);

					jmp(ptr[rip]);
					dq(ret);

					L(queueMeLabel);
					dq(queueMeAddr);

					L(unlockWriteLabel);
					dq(unlockWriteAddr);
				}
			};

			Tramp t(target.address() + 0x5, REL::Offset(0x1CA7D50).address(), REL::Offset(0x1B10C00).address());

			auto& trampoline = F4SE::GetTrampoline();
			void* buf = trampoline.allocate(t);
			trampoline.write_branch<5>(target.address(), buf);
		}
	};
	
	void Install()
	{
		Configs::Load();

		if (Configs::PatchQueueReferenceLockScope)
		{
			QueueReferenceLockScopePatch::Install();
		}
	}
}
