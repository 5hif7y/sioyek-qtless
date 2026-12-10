#include "new_file_checker.h"
#include "main_widget.h"
#include <algorithm>

extern std::wstring PAPERS_FOLDER_PATH;

void NewFileChecker::get_dir_files_helper(const std::filesystem::path& parent_path, std::vector<std::wstring>& paths) {
    std::error_code ec;
    if (!std::filesystem::exists(parent_path, ec) || !std::filesystem::is_directory(parent_path, ec)) {
        return;
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(parent_path, std::filesystem::directory_options::skip_permission_denied, ec)) {
        if (ec) continue;
        if (entry.is_regular_file(ec)) {
            paths.push_back(entry.path().wstring());
        }
    }
}

std::vector<std::wstring> NewFileChecker::get_dir_files() {
    std::vector<std::wstring> res;
    if (!path.empty()) {
        get_dir_files_helper(std::filesystem::path(path), res);
    }
    return res;
}

void NewFileChecker::update_files() {
    last_files = get_dir_files();
}

std::wstring NewFileChecker::get_lastest_new_file_path() {
    auto new_files = get_dir_files();

    for (const auto& new_file : new_files) {
        bool found = false;
        for (const auto& prev_file : last_files) {
            if (prev_file == new_file) {
                found = true;
                break;
            }
        }
        if (!found) {
            std::filesystem::path p(new_file);
            if (p.extension() == ".pdf" || p.extension() == L".pdf") {
                return new_file;
            }
        }
    }
    return L"";
}

NewFileChecker::NewFileChecker(std::wstring dirpath, MainWidget* main_widget) : path(dirpath) {
    if (!dirpath.empty()) {
        update_files();
    }
}
