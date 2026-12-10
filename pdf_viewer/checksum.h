#pragma once
#include <string>
#include <unordered_map>
#include <utility>
#include <optional>
#include <vector>

std::string compute_checksum(const std::wstring& file_name);

class CachedChecksummer {
private:
    std::unordered_map<std::wstring, std::string> cached_checksums;
    std::unordered_map<std::string, std::vector<std::wstring>> cached_paths;

public:
    CachedChecksummer(const std::vector<std::pair<std::wstring, std::wstring>>* loaded_checksums);
    std::string get_checksum(std::wstring file_path);
    std::optional<std::string> get_checksum_fast(std::wstring file_path);
    std::optional<std::wstring> get_path(std::string checksum);
    int num_docs_with_checksum(std::string checksum);
};