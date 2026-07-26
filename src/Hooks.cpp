#include "Hooks.h"

#include "xbyak/xbyak.h"

#include "Configs.h"
#include "Hashs.h"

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
	
	class F4SETaskExecutionBudgetPatch
	{
	public:
		static void Install()
		{
			if (!VerifyHash())
			{
				return;
			}

			{
				std::uintptr_t targetAddr = GetF4SEBase() + 0x165A0;
				std::uintptr_t originalFuncAddr = GetF4SEBase() + 0xCF150;

				struct tramp : Xbyak::CodeGenerator
				{
					tramp(std::uintptr_t retAddr, std::uintptr_t orgAddr)
					{
						Xbyak::Label hookLabel;

						push(rdi);
						sub(rsp, 0x20);

						mov(rax, orgAddr);
						call(ptr[rax]);

						push(rax);
						sub(rsp, 0x28);
						call(ptr[rip + hookLabel]);
						add(rsp, 0x28);
						pop(rax);

						jmp(ptr[rip]);
						dq(retAddr);

						L(hookLabel);
						dq((std::uintptr_t)EnterHook);
					}
				};

				tramp t(targetAddr + 0x0C, originalFuncAddr);

				auto& trampoline = F4SE::GetTrampoline();
				void* buf = trampoline.allocate(t);
				WriteBranch(targetAddr, (std::uintptr_t)buf);
			}

			{
				std::uintptr_t targetAddr = GetF4SEBase() + 0x16646;
				std::uintptr_t queueSizeAddr = GetF4SEBase() + 0xCF570;
				std::uintptr_t jmpAddr = GetF4SEBase() + 0x165E0;

				struct tramp : Xbyak::CodeGenerator
				{
					tramp(std::uintptr_t retAddr, std::uintptr_t queueSizeAddr, std::uintptr_t jmpAddr)
					{
						Xbyak::Label hookLabel;
						Xbyak::Label jmpLabel;

						push(rcx);
						push(rdx);
						push(r8);
						push(r9);
						push(r10);
						push(r11);
						sub(rsp, 0x28);

						call(ptr[rip + hookLabel]);

						add(rsp, 0x28);
						pop(r11);
						pop(r10);
						pop(r9);
						pop(r8);
						pop(rdx);
						pop(rcx);

						test(al, al);
						jne("BREAK");

						mov(r8, queueSizeAddr);
						mov(r8, ptr[r8]);
						test(r8, r8);
						jne("JMP");

						L("BREAK");
						jmp(ptr[rip]);
						dq(retAddr);

						L("JMP");
						jmp(ptr[rip + jmpLabel]);

						L(hookLabel);
						dq((std::uintptr_t)ExitHook);

						L(jmpLabel);
						dq(jmpAddr);
					}
				};

				tramp t(targetAddr + 0x0C, queueSizeAddr, jmpAddr);

				auto& trampoline = F4SE::GetTrampoline();
				void* buf = trampoline.allocate(t);
				WriteBranch(targetAddr, (std::uintptr_t)buf);
			}
		}

	private:
		static constexpr const char* F4SE_DLL_NAME = "f4se_1_10_163.dll";
		static constexpr const char* F4SE_DLL_0_6_23_HASH = "2CFEB4C57A832482004541542F60CB5BECB046B18E55521F96458007C5C129F3A63A436E8F7F808393CBCFA8FD2914742045B4C5F86F4302267F2887FEF362B6";

		inline static thread_local LONGLONG taskBudgetDeadline_{};

		static std::uintptr_t GetF4SEBase()
		{
			HMODULE h = GetModuleHandleA(F4SE_DLL_NAME);
			return reinterpret_cast<std::uintptr_t>(h);
		}

		static bool VerifyHash()
		{
			mmio::mapped_file_source file;
			if (!file.open(F4SE_DLL_NAME))
			{
				logger::error("F4SE DLL not found");
				return false;
			}

			const auto hash = Hashs::SHA512({ file.data(), file.size() });
			if (!hash)
			{
				logger::error("F4SE DLL hash calculation failed");
				return false;
			}

			logger::info("F4SE DLL hash found \"{}\"", *hash);

			if (*hash == F4SE_DLL_0_6_23_HASH)
			{
				logger::info("F4SETaskInterface patch: compatible version found (0.6.23)"); 
			}
			else
			{
				logger::error("F4SETaskInterface patch: no compatible version found");
				return false;
			}

			return true;
		}

		static void WriteBranch(std::uintptr_t src, std::uintptr_t dst)
		{
			// mov rax, dst
			std::array<std::uint8_t, 2> movInst = { 0x48, 0xB8 };
			REL::safe_write(src, movInst.data(), movInst.size());
			REL::safe_write(src + 2, dst);

			// jmp rax
			std::array<std::uint8_t, 2> jmpInst = { 0xFF, 0xE0 };
			REL::safe_write(src + 0xA, jmpInst.data(), jmpInst.size());
		}

		static void EnterHook()
		{
			static const auto qpcFrequency = []() {
				LARGE_INTEGER frequency{};
				QueryPerformanceFrequency(&frequency);
				return static_cast<double>(frequency.QuadPart);
			}();

			LARGE_INTEGER startTime;
			QueryPerformanceCounter(&startTime);
			const auto budgetTicks = static_cast<LONGLONG>(std::ceil(Configs::F4SETaskExecutionBudgetMs * qpcFrequency / 1000.0));
			taskBudgetDeadline_ = startTime.QuadPart + budgetTicks;
		}

		static bool ExitHook()
		{
			LARGE_INTEGER currentTime;
			QueryPerformanceCounter(&currentTime);
			return currentTime.QuadPart >= taskBudgetDeadline_;
		}
	};

	void Install()
	{
		Configs::Load();

		if (Configs::PatchQueueReferenceLockScope)
		{
			QueueReferenceLockScopePatch::Install();
		}

		if (Configs::PatchF4SETaskExecutionBudget)
		{
			F4SETaskExecutionBudgetPatch::Install();
		}
	}
}
