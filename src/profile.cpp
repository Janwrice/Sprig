// SPDX-License-Identifier: MIT
#include "profile.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>

namespace sprig {
namespace fs = std::filesystem;

bool Preferences::load(const fs::path& folder) {
    std::ifstream in(folder/"neo.ini");
    Preferences next;
    if (!(in >> next.tile >> next.grouped >> next.timeline >> next.collapsed)) return false;
    next.tile = std::clamp(next.tile, 32, 384);
    // The original Sprig preferences contained just these first four values.
    in >> std::ws;
    if (!in.eof()) {
        bool name;
        if (!(in >> next.dark >> next.showNames >> name >> next.order.ascending)) return false;
        next.order.key = name ? SortKey::Name : SortKey::Modified;
    }
    *this = next;
    return true;
}

bool Preferences::save(const fs::path& folder) const {
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec) return false;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    auto temp = folder/("neo.ini.tmp-"+std::to_string(stamp));
    std::ofstream out(temp);
    out << tile << ' ' << grouped << ' ' << timeline << ' ' << collapsed << '\n'
        << dark << ' ' << showNames << ' ' << (order.key==SortKey::Name) << ' ' << order.ascending << '\n';
    out.close();
    if (out) {
        fs::rename(temp, folder/"neo.ini", ec);
        if (!ec) return true;
    }
    fs::remove(temp,ec);
    return false;
}

namespace {
std::shared_ptr<const LegacyAlbum> readCache(const fs::path& file) {
    std::error_code ec;
    if (!fs::is_regular_file(file,ec) || fs::file_size(file,ec)>32*1024*1024 || ec) return {};
    std::ifstream in(file,std::ios::binary);
    auto album = std::make_shared<LegacyAlbum>();
    auto& prefs = album->prefs;
    int order, density;
    std::string tag;
    if (!(in >> tag >> order >> density >> prefs.dark) || tag!="Zhitou-1" ||
        order<0 || order>3 || density<0 || density>2) return {};
    constexpr int sizes[] = {296,212,150};
    prefs.tile = sizes[density];
    prefs.order = {order<2 ? SortKey::Modified : SortKey::Name, order==1 || order==2};
    prefs.showNames = true;
    prefs.grouped = false;
    while (in >> tag) {
        if (tag=="end") {
            in >> std::ws;
            return in.eof() && !in.bad() ? album : nullptr;
        }
        std::string s;
        if (!(in >> std::quoted(s)) || s.empty() || s.find('\0')!=std::string::npos) return {};
        try {
            auto path = fs::u8path(s).lexically_normal().make_preferred();
            if (!path.is_absolute()) return {};
            if (tag=="folder") album->roots.push_back(path.u8string());
            else if (tag=="favorite") album->favorites.push_back(path.u8string());
            else return {};
        } catch (const std::exception&) { return {}; }
    }
    return {};
}
}

Profile chooseProfile(const fs::path& executableDir, const fs::path& userData) {
    if (executableDir.empty()) return {userData.u8string(), {}};
    const auto portable = executableDir/"Sprig-NEO-data";
    std::error_code ec;
    auto existing = [&](const fs::path& dir) {
        return fs::exists(dir/"library-neo.sqlite",ec) || fs::exists(dir/"neo.ini",ec);
    };
    // Keep established profiles in place, with portable data taking priority.
    if (existing(portable)) return {portable.u8string(), {}};
    if (existing(userData)) return {userData.u8string(), {}};
    fs::create_directories(portable,ec);
    const auto& folder = ec ? userData : portable;
    return {folder.u8string(), readCache(executableDir/"zhitou.cache")};
}
} // namespace sprig
