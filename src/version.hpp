// Release version rules for the update notice. Plain C++ so the native tests can check them.
#pragma once

#include <array>
#include <optional>
#include <string>

namespace rally {

// "1.2.3" only: digits and two dots, each part at most 5 digits. Anything else (prerelease tags, "v1.2", junk) is ignored.
inline std::optional<std::array<int, 3>> parseVersion(const std::string &text)
{
	std::array<int, 3> parts{0, 0, 0};
	size_t index = 0, digits = 0;
	for (char c : text) {
		if (c >= '0' && c <= '9') {
			if (++digits > 5)
				return std::nullopt;
			parts[index] = parts[index] * 10 + (c - '0');
		} else if (c == '.' && digits > 0 && index < 2) {
			++index;
			digits = 0;
		} else {
			return std::nullopt;
		}
	}
	if (index != 2 || digits == 0)
		return std::nullopt;
	return parts;
}

// True only when both are valid versions and latest is strictly newer.
inline bool isNewerVersion(const std::string &latest, const std::string &current)
{
	const auto a = parseVersion(latest), b = parseVersion(current);
	return a && b && *a > *b;
}

} // namespace rally
