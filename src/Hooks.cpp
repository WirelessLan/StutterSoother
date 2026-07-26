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
	
	class F4SETaskQueuePatch
	{
	public:
		static void Install()
		{
			if (!VerifyHash())
			{
				return;
			}

			try
			{
				queue_ = std::make_unique<MPSCQueue<F4SE::ITaskDelegate*>>(Configs::F4SETaskQueueCapacity);
			}
			catch (const std::bad_alloc&)
			{
				F4SE::stl::report_and_fail(fmt::format("F4SE task queue allocation failed. (capacity: {})", Configs::F4SETaskQueueCapacity));
			}

			{
				std::uintptr_t targetAddr = GetF4SEBase() + 0x165A0;
				REL::Relocation<std::uintptr_t> retAddr{ REL::Offset(0x00D57FA0) };

				struct tramp : Xbyak::CodeGenerator
				{
					tramp(std::uintptr_t retAddr)
					{
						mov(ptr[rsp+0x10], rbx);
						jmp(ptr[rip]);
						dq(retAddr);
					}
				};

				tramp t(retAddr.address() + 0x5);

				auto& trampoline = F4SE::GetTrampoline();
				void* buf = trampoline.allocate(t);
				originalFunc_ = reinterpret_cast<func_t>(buf);
				WriteBranch(targetAddr, reinterpret_cast<std::uintptr_t>(ProcessQueuesHook));
			}

			{
				std::uintptr_t targetAddr = GetF4SEBase() + 0x16680;
				WriteBranch(targetAddr, reinterpret_cast<std::uintptr_t>(AddTaskHook));
			}
		}

	private:
		static constexpr const char* F4SE_DLL_NAME = "f4se_1_10_163.dll";
		static constexpr const char* F4SE_DLL_0_6_23_HASH = "2CFEB4C57A832482004541542F60CB5BECB046B18E55521F96458007C5C129F3A63A436E8F7F808393CBCFA8FD2914742045B4C5F86F4302267F2887FEF362B6";

#pragma warning(push)
#pragma warning(disable: 4324)
		template <class T>
		class MPSCQueue
		{
			static_assert(std::is_trivially_copyable_v<T>, "T must be a POD type or pointer");

		private:
			struct Cell
			{
				std::atomic<std::uint64_t> sequence;
				T value;
			};

		public:
			explicit MPSCQueue(std::size_t capacity) : capacity_(capacity), buffer_(std::make_unique<Cell[]>(capacity))
			{
				for (std::size_t i = 0; i < capacity_; ++i)
				{
					buffer_[static_cast<std::size_t>(i)].sequence.store(i, std::memory_order_relaxed);
				}
			}

			MPSCQueue(const MPSCQueue&) = delete;
			MPSCQueue& operator=(const MPSCQueue&) = delete;

			bool try_push(T value)
			{
				const auto capacity = static_cast<std::uint64_t>(capacity_);

				Cell* cell;
				auto position = tail_.load(std::memory_order_relaxed);

				for (;;)
				{
					cell = &buffer_[static_cast<std::size_t>(position % capacity)];
					const auto sequence = cell->sequence.load(std::memory_order_acquire);
					const auto difference = static_cast<std::int64_t>(sequence - position);

					if (difference == 0)
					{
						if (tail_.compare_exchange_weak(position, position + 1, std::memory_order_relaxed, std::memory_order_relaxed))
						{
							break;
						}
					}
					else if (difference < 0)
					{
						return false;
					}
					else
					{
						position = tail_.load(std::memory_order_relaxed);
					}
				}

				cell->value = value;
				cell->sequence.store(position + 1, std::memory_order_release);

				return true;
			}

			bool try_pop(T& value)
			{
				const auto capacity = static_cast<std::uint64_t>(capacity_);
				
				const auto position = head_;
				auto& cell = buffer_[static_cast<std::size_t>(position % capacity)];
				const auto sequence = cell.sequence.load(std::memory_order_acquire);

				if (sequence != position + 1)
				{
					return false;
				}

				value = cell.value;

				cell.sequence.store(position + capacity, std::memory_order_release);

				head_ = position + 1;
				return true;
			}

			[[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

		private:
			const std::size_t capacity_;
			alignas(64) std::atomic<std::uint64_t> tail_{ 0 };
			alignas(64) std::uint64_t head_ = 0;
			
			std::unique_ptr<Cell[]> buffer_;
		};
#pragma warning(pop)

		using func_t = std::uint32_t(*)(void*, float, std::uint32_t);
		inline static func_t originalFunc_ = nullptr;
		
		inline static std::unique_ptr<MPSCQueue<F4SE::ITaskDelegate*>> queue_;
		inline static LONGLONG taskBudgetDeadline_{};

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

		static std::uint32_t ProcessQueuesHook(void* queue, float timeout, std::uint32_t arg3)
		{
			const auto result = originalFunc_(queue, timeout, arg3);

			bool processedTask = false;
			EnterHook();

			while (!processedTask || !ExitHook())
			{
				F4SE::ITaskDelegate* task = nullptr;
				if (!queue_->try_pop(task))
				{
					break;
				}

				task->Run();
				delete task;

				processedTask = true;
			}

			return result;
		}

		static void AddTaskHook(F4SE::ITaskDelegate* task)
		{
			if (!queue_->try_push(task))
			{
				F4SE::stl::report_and_fail(fmt::format("F4SE task queue overflow. Increase uF4SETaskQueueCapacity. (capacity: {})", queue_->capacity()));
			}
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
			const auto budgetTicks = static_cast<LONGLONG>(std::ceil(Configs::F4SETaskQueueExecutionBudgetMs * qpcFrequency / 1000.0));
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

		if (Configs::PatchF4SETaskQueue)
		{
			F4SETaskQueuePatch::Install();
		}
	}
}
