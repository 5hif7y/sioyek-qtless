#include <fstream>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <mupdf/fitz.h>

#include "checksum.h"

std::string compute_checksum(const std::wstring& file_name)
{
    std::filesystem::path fspath(file_name);
    std::ifstream infile(fspath, std::ios::binary);
    if (!infile.is_open())
    {
        return "";
    }

    fz_md5 state;
    fz_md5_init(&state);

    const size_t buffer_size = 65536;
    char buffer[buffer_size];

    while (infile.read(buffer, buffer_size) || infile.gcount() > 0)
    {
        fz_md5_update(&state, reinterpret_cast<const unsigned char*>(buffer), infile.gcount());
    }

    unsigned char digest[16];
    fz_md5_final(&state, digest);

    std::ostringstream ss;
    ss << std::hex << std::setfill('0');
    for (int i = 0; i < 16; i++)
    {
        ss << std::setw(2) << static_cast<unsigned int>(digest[i]);
    }
    return ss.str();
}

CachedChecksummer::CachedChecksummer(const std::vector<std::pair<std::wstring, std::wstring>>* loaded_checksums) {
    if (loaded_checksums) {
        for (const auto& [path, checksum_] : *loaded_checksums) {
            std::string checksum(checksum_.begin(), checksum_.end());
            cached_checksums[path] = checksum;
            cached_paths[checksum].push_back(path);
        }
    }
}

std::optional<std::string> CachedChecksummer::get_checksum_fast(std::wstring file_path) {
    // return the checksum only if it is alreay precomputed in cache
    if (cached_checksums.find(file_path) != cached_checksums.end()) {
        return cached_checksums[file_path];
    }
    return {};
}

std::string CachedChecksummer::get_checksum(std::wstring file_path) {

    auto cached_checksum = get_checksum_fast(file_path);

    if (!cached_checksum) {
        std::string checksum = compute_checksum(file_path);
        cached_checksums[file_path] = checksum;
        cached_paths[checksum].push_back(file_path);
    }
    return cached_checksums[file_path];

}

std::optional<std::wstring> CachedChecksummer::get_path(std::string checksum) {
    const std::vector<std::wstring> paths = cached_paths[checksum];

    for (const auto& path_string : paths) {
        if (std::filesystem::exists(std::filesystem::path(path_string))) {
            return path_string;
        }
    }
    return {};
}

int CachedChecksummer::num_docs_with_checksum(std::string checksum) {
    if (cached_paths.find(checksum) != cached_paths.end()) {
        return cached_paths[checksum].size();
    }
    return 0;
}