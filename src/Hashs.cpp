#include "Hashs.h"

#include <Windows.h>
#include <bcrypt.h>

#define NT_SUCCESS(a_status) (a_status >= 0)

namespace Hashs
{
	std::optional<std::string> SHA512(std::span<const std::byte> a_data)
	{
		::BCRYPT_ALG_HANDLE algorithm;
		if (!NT_SUCCESS(::BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA512_ALGORITHM, nullptr, 0)))
		{
			logger::error("failed to open algorithm provider"sv);
			return std::nullopt;
		}

		const F4SE::stl::scope_exit delAlgorithm([&]()
		{
			assert(NT_SUCCESS(::BCryptCloseAlgorithmProvider(algorithm, 0)));
		});

		::BCRYPT_HASH_HANDLE hash;
		if (!NT_SUCCESS(::BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0)))
		{
			logger::error("failed to create hash"sv);
			return std::nullopt;
		}

		const F4SE::stl::scope_exit delHash([&]()
		{
			assert(NT_SUCCESS(::BCryptDestroyHash(hash)));
		});

		if (!NT_SUCCESS(::BCryptHashData(hash, reinterpret_cast<::PUCHAR>(const_cast<std::byte*>(a_data.data())), static_cast<::ULONG>(a_data.size()), 0)))
		{
			logger::error("failed to hash data"sv);
			return std::nullopt;
		}

		::DWORD hashLen = 0;
		::ULONG discard = 0;
		if (!NT_SUCCESS(::BCryptGetProperty(hash, BCRYPT_HASH_LENGTH, reinterpret_cast<::PUCHAR>(&hashLen), sizeof(hashLen), &discard, 0)))
		{
			logger::error("failed to get property"sv);
			return std::nullopt;
		}

		std::vector<::UCHAR> buffer(static_cast<std::size_t>(hashLen));

		if (!NT_SUCCESS(::BCryptFinishHash(hash, buffer.data(), static_cast<::ULONG>(buffer.size()), 0)))
		{
			logger::error("failed to finish hash"sv);
			return std::nullopt;
		}

		std::string result;
		result.reserve(buffer.size() * 2);

		for (const auto byte : buffer)
		{
			result += fmt::format("{:02X}"sv, byte);
		}

		return result;
	}
}
