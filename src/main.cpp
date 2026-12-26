#include "gallery.hpp"
#include "eui/dsl_app.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace app {

static std::string systemFont() {
    std::error_code ec;
    for (const char* path : {
#if defined(_WIN32)
        "C:/Windows/Fonts/msyhbd.ttc", "C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simhei.ttf"
#elif defined(__APPLE__)
        "/System/Library/Fonts/PingFang.ttc",
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf"
#else
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/google-noto-sans-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc"
#endif
    }) {
        if (std::filesystem::is_regular_file(path, ec)) return path;
    }
    return {};
}

static DslAppConfig configure() {
    using zhitou::gallery;
    int w = 1200, h = 780;
    float scale = 1;
    if (auto* monitor = glfwGetPrimaryMonitor()) {
        int areaWidth = 0, areaHeight = 0;
        glfwGetMonitorWorkarea(monitor, nullptr, nullptr, &areaWidth, &areaHeight);
#ifndef __APPLE__
        glfwGetMonitorContentScale(monitor, &scale, nullptr);
#endif
        if (areaWidth > 0) w = std::min(int(w * scale), areaWidth - 64);
        if (areaHeight > 0) h = std::min(int(h * scale), areaHeight - 80);
    }
    return DslAppConfig{}.title("枝头").appId("io.github.ltabsyy.zhitou")
        .pageId("zhitou").windowSize(w, h)
        .minWindowSize(std::min(w, int(720 * scale)), std::min(h, int(500 * scale)))
        .iconPath("").textFont(systemFont()).background("#fdfdfb")
        .showDebugStatsInTitle(false).showDebugOverlay(false)
        .windowDarkMode([] { return gallery().dark(); })
        .onStart([] { gallery().start(); })
        .onKeyEvent([](const eui::KeyEvent& event) { gallery().key(event); })
        .onFileDrop([](const eui::FileDropEvent& event) { gallery().addFolders(event.paths); })
        .onShutdown([] { gallery().shutdown(); });
}

const DslAppConfig& dslAppConfig() {
    static const auto config = configure();
    return config;
}

void compose(eui::Ui& ui, const eui::Screen& screen) {
    zhitou::gallery().compose(ui, screen);
}

} // namespace app
