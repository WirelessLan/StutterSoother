#pragma once

namespace Hashs
{
	std::optional<std::string> SHA512(std::span<const std::byte> a_data);
}
