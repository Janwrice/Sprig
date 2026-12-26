#include "library.hpp"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace zhitou {

fs::path cacheLocation() {
    // The launcher, a file dialog, or the windowing library can change CWD.
    // Always derive the portable cache path from the running executable.
    fs::path executable;
#ifdef _WIN32
    std::wstring buffer(32768, L'\0');
    auto count = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (count == 0 || count == buffer.size()) return {};
    buffer.resize(count);
    executable = buffer;
#elif defined(__APPLE__)
    std::uint32_t count = 0;
    _NSGetExecutablePath(nullptr, &count);
    std::vector<char> buffer(count);
    if (_NSGetExecutablePath(buffer.data(), &count) != 0) return {};
    std::error_code ec;
    executable = fs::canonical(buffer.data(), ec);
    if (ec) return {};
#else
    std::error_code ec;
    executable = fs::read_symlink("/proc/self/exe", ec);
    if (ec) return {};
#endif
    return executable.parent_path() / "zhitou.cache";
}

LoadResult loadLibrary(const fs::path& file, Library& library) {
    std::error_code ec;
    if (file.empty()) return LoadResult::Invalid;
    if (!fs::exists(file, ec)) return ec ? LoadResult::Invalid : LoadResult::Missing;
    if (fs::file_size(file, ec) > 32 * 1024 * 1024 || ec) return LoadResult::Invalid;
    std::ifstream input(file, std::ios::binary);
    Library next;
    std::string tag;
    int order;
    if (!(input >> tag >> order >> next.density >> next.dark) || tag != "Zhitou-1" ||
        order < 0 || order > 3 || next.density < 0 || next.density > 2)
        return LoadResult::Invalid;
    next.order = static_cast<Order>(order);
    Paths seen;
    while (input >> tag) {
        if (tag == "end") {
            input >> std::ws;
            if (!input.eof() || input.bad()) return LoadResult::Invalid;
            library = std::move(next);
            return LoadResult::Loaded;
        }
        std::string utf8;
        if (!(input >> std::quoted(utf8)) || utf8.empty() ||
            utf8.find('\0') != std::string::npos) return LoadResult::Invalid;
        fs::path path;
        try {
            path = fs::u8path(utf8).lexically_normal().make_preferred();
        } catch (const std::exception&) {
            return LoadResult::Invalid;
        }
        if (!path.is_absolute()) return LoadResult::Invalid;
        if (tag == "folder") {
            if (seen.insert(path).second) next.folders.push_back(std::move(path));
        } else if (tag == "favorite") {
            next.favorites.insert(std::move(path));
        } else return LoadResult::Invalid;
    }
    return LoadResult::Invalid;
}

bool saveLibrary(const fs::path& file, const Library& library) {
    if (file.empty()) return false;
    std::ostringstream data;
    data << "Zhitou-1 " << static_cast<int>(library.order) << ' ' << library.density
         << ' ' << library.dark << '\n';
    for (const auto& path : library.folders)
        data << "folder " << std::quoted(path.u8string()) << '\n';
    for (const auto& path : library.favorites)
        data << "favorite " << std::quoted(path.u8string()) << '\n';
    data << "end\n";
    if (!data || data.tellp() > 32 * 1024 * 1024) return false;

    // Replace only after a complete write. An interruption leaves the last
    // valid library intact, even when the file is on a removable device.
    fs::path temp = file;
    temp += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::ofstream output(temp, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    output << data.str();
    output.close();
    std::error_code ec;
    if (output) {
#ifdef _WIN32
        if (MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
#else
        fs::rename(temp, file, ec);
        if (!ec) return true;
#endif
    }
    fs::remove(temp, ec);
    return false;
}

} // namespace zhitou
