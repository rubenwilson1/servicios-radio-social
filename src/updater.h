#pragma once
#include <wx/string.h>
#include <filesystem>
#include <cstdint>
#include <string>

namespace social {
struct Update {
    enum class Status { Available, NoRelease, Current, Error } status = Status::Error;
    std::string tag, hash;
    uint64_t size = 0;
};
Update CheckUpdate();
bool DownloadUpdate(const Update& update, const std::filesystem::path& file);
}
