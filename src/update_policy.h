#pragma once
#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>

namespace social {
using Version = std::array<unsigned, 3>;
inline std::optional<Version> ParseStableTag(std::string_view tag) {
    if (tag.empty() || tag.front() != 'v') return std::nullopt;
    tag.remove_prefix(1);
    Version out{};
    for (size_t i = 0; i < out.size(); ++i) {
        const auto dot = tag.find('.');
        if ((dot == std::string_view::npos) != (i == out.size() - 1)) return std::nullopt;
        const auto piece = tag.substr(0, dot);
        if (piece.empty() || piece.size() > 5 || (piece.size() > 1 && piece.front() == '0')) return std::nullopt;
        const auto parsed = std::from_chars(piece.data(), piece.data() + piece.size(), out[i]);
        if (parsed.ec != std::errc{} || parsed.ptr != piece.data() + piece.size()) return std::nullopt;
        if (dot != std::string_view::npos) tag.remove_prefix(dot + 1);
    }
    return out;
}
inline bool IsReleaseDigest(std::string_view hex) {
    if (hex.size() != 64) return false;
    for (const auto ch : hex) {
        if (!(ch >= '0' && ch <= '9') && !(ch >= 'a' && ch <= 'f')) return false;
    }
    return true;
}
}
