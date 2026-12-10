#include <filesystem>
#include "path.h"
#include "utils.h"

Path::Path() : Path(L"")
{
}

Path::Path(std::wstring pathname)
{
    pathname = strip_string(pathname);
    canon_path = get_canonical_path(pathname);
}

Path Path::slash(const std::wstring& suffix) const
{
    std::wstring new_path = concatenate_path(get_path(), suffix);
    return Path(new_path);
}

std::optional<std::wstring> Path::filename() const
{
    std::vector<std::wstring> all_parts;
    parts(all_parts);
    if (all_parts.size() > 0) {
        return all_parts[all_parts.size() - 1];
    }
    return {};
}

std::optional<std::wstring> Path::filename_no_ext() const
{
    std::optional<std::wstring> name_ = filename();
    if (name_) {
        std::wstring name = name_.value();
        if (name.size() >= 4 && name.compare(name.size() - 4, 4, L".pdf") == 0) {
            return name.substr(0, name.size() - 4);
        }
        else {
            return name;
        }
    }
    return {};
}

Path Path::file_parent() const
{
    std::filesystem::path p(get_path());
    return Path(p.parent_path().wstring());
}

std::wstring Path::get_path() const
{
#ifdef SIOYEK_ANDROID
    if (canon_path.substr(0, 2) == L"/:") {
        return canon_path.substr(1, canon_path.size() - 1);
    }
    if (canon_path.substr(0, 9) == L"content:/") {
        return canon_path;
    }
    if (canon_path[0] == ':') {
        return canon_path;
    }
#endif

    if (canon_path.size() == 0) return canon_path;

#ifdef _WIN32
    return canon_path;
#else
    if (canon_path[0] != '/') {
        return L"/" + canon_path;
    }
    else {
        return  canon_path;
    }
#endif
}

std::string Path::get_path_utf8() const
{
    return std::move(utf8_encode(get_path()));
}

void Path::create_directories()
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(canon_path), ec);
}

bool Path::dir_exists() const
{
    std::error_code ec;
    return std::filesystem::is_directory(std::filesystem::path(canon_path), ec);
}

bool Path::file_exists() const
{
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::path(canon_path), ec);
}

void Path::parts(std::vector<std::wstring>& res) const
{
    split_path(canon_path, res);
}

std::wostream& operator<<(std::wostream& stream, const Path& path) {
    stream << path.get_path();
    return stream;
}

void copy_file(Path src, Path dst)
{
    std::error_code ec;
    std::filesystem::copy_file(
        std::filesystem::path(src.get_path()),
        std::filesystem::path(dst.get_path()),
        std::filesystem::copy_options::overwrite_existing,
        ec);
}
