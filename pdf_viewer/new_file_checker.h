#pragma once

#include <vector>
#include <string>
#include <filesystem>

class MainWidget;

class NewFileChecker {
private:
    std::vector<std::wstring> last_files;
    std::wstring path;
    void get_dir_files_helper(const std::filesystem::path& parent_path, std::vector<std::wstring>& paths);

public:
    std::vector<std::wstring> get_dir_files();
    void update_files();
    std::wstring get_lastest_new_file_path();
    NewFileChecker(std::wstring dirpath, MainWidget* main_widget);
};
