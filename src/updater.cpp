#include "updater.h"
#include "update_policy.h"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace social {
namespace {
constexpr wchar_t Feed[] = L"/repos/rubenwilson1/ServiciosRadioSocial-Updates/releases/latest";
constexpr char Asset[] = "ServiciosRadioSocial_Setup.exe";
constexpr char BrowserPrefix[] = "https://github.com/rubenwilson1/ServiciosRadioSocial-Updates/releases/download/";
constexpr unsigned MaxBody = 2 * 1024 * 1024;
constexpr uint64_t MaxInstaller = 128 * 1024 * 1024;
struct HttpClose { void operator()(void* h) const { if (h) WinHttpCloseHandle(h); } };
using Http = std::unique_ptr<void, HttpClose>;
struct Hash {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::vector<unsigned char> state;
    ~Hash() { if (hash) BCryptDestroyHash(hash); if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0); }
    bool Init() {
        DWORD bytes = 0, length = 0;
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0 ||
            BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&length), sizeof(length), &bytes, 0) < 0 || !length) return false;
        state.resize(length);
        return BCryptCreateHash(algorithm, &hash, state.data(), length, nullptr, 0, 0) >= 0;
    }
    bool Append(unsigned char* bytes, DWORD n) { return BCryptHashData(hash, bytes, n, 0) >= 0; }
    std::string Digest() {
        unsigned char bytes[32];
        if (BCryptFinishHash(hash, bytes, sizeof(bytes), 0) < 0) return {};
        constexpr char hex[] = "0123456789abcdef";
        std::string out;
        for (auto b : bytes) { out += hex[b >> 4]; out += hex[b & 15]; }
        return out;
    }
};

// Call only with fixed GitHub endpoints and reconstructed, version-validated paths.
template<class Consumer>
unsigned Get(const wchar_t* host, const wchar_t* path, bool asset, Consumer consumer) {
    Http session(WinHttpOpen(L"ServiciosRadioSocial", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                             WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) return 0;
    WinHttpSetTimeouts(session.get(), 5000, 8000, 8000, 12000);
#ifdef SRS_LOOPBACK_UPDATE_TEST
    (void)host;
    session.reset(WinHttpOpen(L"ServiciosRadioSocial CI", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0));
    if (!session) return 0;
    WinHttpSetTimeouts(session.get(), 5000, 8000, 8000, 12000);
    Http connection(WinHttpConnect(session.get(), L"127.0.0.1", 38543, 0));
    constexpr DWORD requestFlags = 0;
#else
    Http connection(WinHttpConnect(session.get(), host, INTERNET_DEFAULT_HTTPS_PORT, 0));
    constexpr DWORD requestFlags = WINHTTP_FLAG_SECURE;
#endif
    if (!connection) return 0;
    Http request(WinHttpOpenRequest(connection.get(), L"GET", path, nullptr,
                                   WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, requestFlags));
    if (!request) return 0;
#ifdef SRS_LOOPBACK_UPDATE_TEST
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
#else
    DWORD policy = asset ? WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
#endif
    if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy))) return 0;
    const auto headers = asset ? L"Accept: application/octet-stream\r\n" : L"Accept: application/vnd.github+json\r\n";
    if (!WinHttpSendRequest(request.get(), headers, static_cast<DWORD>(-1), nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr)) return 0;
    DWORD status = 0, bytes = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &bytes, WINHTTP_NO_HEADER_INDEX)) return 0;
    if (status != 200) return status;
    unsigned char buffer[32768];
    while (true) {
        DWORD count = 0;
        if (!WinHttpReadData(request.get(), buffer, sizeof(buffer), &count)) return 0;
        if (!count) return 200;
        if (!consumer(buffer, count)) return 0;
    }
}
}

Update CheckUpdate() {
    Update out;
    std::string body;
    const auto status = Get(L"api.github.com", Feed, false, [&](unsigned char* data, DWORD count) {
        if (body.size() + count > MaxBody) return false;
        body.append(reinterpret_cast<const char*>(data), count);
        return true;
    });
    if (status == 404) { out.status = Update::Status::NoRelease; return out; }
    if (status != 200) return out;
    try {
        const auto feed = nlohmann::json::parse(body);
        if (feed.at("draft").get<bool>() || feed.at("prerelease").get<bool>()) return out;
        out.tag = feed.at("tag_name").get<std::string>();
        const auto candidate = ParseStableTag(out.tag);
        const auto current = ParseStableTag(SRS_VERSION_TAG);
        if (!candidate || !current) return out;
        if (*candidate <= *current) { out.status = Update::Status::Current; return out; }
        const auto expected = BrowserPrefix + out.tag + "/" + Asset;
        const auto& assets = feed.at("assets");
        if (!assets.is_array()) return out;
        for (const auto& asset : assets) {
            if (!asset.is_object() || asset.value("name", std::string{}) != Asset) continue;
            const auto digest = asset.value("digest", std::string{});
            if (digest.compare(0, 7, "sha256:") != 0 || !IsReleaseDigest(std::string_view(digest).substr(7)) ||
                asset.at("browser_download_url").get<std::string>() != expected ||
                asset.value("state", std::string{}) != "uploaded") return out;
            const auto size = asset.at("size").get<int64_t>();
            if (size <= 0 || static_cast<uint64_t>(size) > MaxInstaller) return out;
            out.hash = digest.substr(7);
            out.size = static_cast<uint64_t>(size);
            out.status = Update::Status::Available;
            return out;
        }
    } catch (const nlohmann::json::exception&) {}
    return out;
}

bool DownloadUpdate(const Update& update, const std::filesystem::path& file) {
    const auto v = ParseStableTag(update.tag);
    if (!v || !IsReleaseDigest(update.hash) || !update.size || update.size > MaxInstaller) return false;
    const std::string path = std::string("/rubenwilson1/ServiciosRadioSocial-Updates/releases/download/") + update.tag + "/" + Asset;
    std::wstring wide(path.begin(), path.end());
    // CREATE_NEW avoids following a pre-planted file/reparse point at the destination.
    const HANDLE handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    Hash hash;
    uint64_t total = 0;
    const bool ok = hash.Init() && Get(L"github.com", wide.c_str(), true, [&](unsigned char* bytes, DWORD count) {
        total += count;
        if (total > update.size || !hash.Append(bytes, count)) return false;
        DWORD written = 0;
        return WriteFile(handle, bytes, count, &written, nullptr) && written == count;
    }) == 200 && total == update.size && hash.Digest() == update.hash && FlushFileBuffers(handle);
    CloseHandle(handle);
    if (!ok) DeleteFileW(file.c_str());
    return ok;
}
}
