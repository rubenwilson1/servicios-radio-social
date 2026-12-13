#pragma once
#include <string_view>

inline constexpr std::wstring_view WhatsAppOrigin = L"https://web.whatsapp.com";
inline bool IsWhatsAppUrl(std::wstring_view url) {
    if (url.compare(0, WhatsAppOrigin.size(), WhatsAppOrigin) != 0) return false;
    if (url.find(L'\\') != std::wstring_view::npos) return false;
    for (auto c : url) if (c <= 32 || c == 127) return false;
    if (url.size() == WhatsAppOrigin.size()) return true;
    const auto next = url[WhatsAppOrigin.size()];
    return next == L'/' || next == L'?' || next == L'#';
}
