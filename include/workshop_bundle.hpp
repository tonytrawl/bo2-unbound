#pragma once

#include "model.hpp"
#include <algorithm>
#include <cctype>

namespace unbound {

inline unsigned workshopFileLimit(const WorkshopPlugin& item) {
    return item.appBundle ? 4096 : 16;
}
inline std::uint64_t workshopArchiveByteLimit(const WorkshopPlugin& item) {
    return (item.appBundle ? 128ULL : 32ULL) * 1024 * 1024;
}
inline std::uint64_t workshopExpandedByteLimit(const WorkshopPlugin& item) {
    return (item.appBundle ? 256ULL : 64ULL) * 1024 * 1024;
}

// These roots only bound the kinds of files a catalog may approve. Every file
// still needs an exact catalog path and a matching release size and SHA-256.
inline bool validWorkshopArchivePath(const std::string& path, bool appBundle) {
    if (!safeRelativePath(path)) return false;
    const auto leafWithSuffix = [&](const std::string& prefix, const std::string& suffix) {
        if (path.rfind(prefix, 0) != 0) return false;
        const auto leaf = path.substr(prefix.size());
        return leaf.size() > suffix.size() && leaf.find('/') == std::string::npos &&
               leaf.compare(leaf.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    if (leafWithSuffix("wiiu/environments/aroma/plugins/", ".wps") ||
        leafWithSuffix("wiiu/environments/aroma/modules/", ".wms")) return true;
    if (!appBundle) return false;
    std::string lower = path;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });
    if (lower.rfind("wiiu/apps/unbound-hq", 0) == 0 ||
        lower.rfind("wiiu/apps/bo2-unbound", 0) == 0) return false;
    if (leafWithSuffix("wiiu/apps/", ".wuhb")) return true;
    if (path.rfind("wiiu/apps/", 0) == 0) {
        const auto next = path.find('/', 10);
        if (next != std::string::npos && next > 10 &&
            leafWithSuffix(path.substr(0, next + 1), ".wuhb")) return true;
    }
    return leafWithSuffix("wiiu/achievements/lists/", ".txt") ||
           leafWithSuffix("wiiu/achievements/popup/", ".tex") ||
           leafWithSuffix("wiiu/achievements/popup/", ".fnt") ||
           leafWithSuffix("wiiu/achievements/popup/icons/", ".tex") ||
           leafWithSuffix("wiiu/achievements/popup/sounds/", ".pcm") ||
           path == "wiiu/achievements/lists/achievements.json" ||
           leafWithSuffix("wiiu/achievements/popup/icons/", ".pak") ||
           path == "wiiu/achievements/sync/origin.txt";
}

// The publisher feed supplies the exact paths and hashes for each StarPad release.
// Restrict this exception to the curated publisher and its static app assets.
inline bool releaseManagedStarPad(const WorkshopPlugin& plugin) {
    return plugin.appBundle && plugin.key == "STARPAD" &&
        plugin.releaseFeedUrl == "https://raw.githubusercontent.com/tonytrawl/bo2-unbound/main/workshop-starpad-release.txt";
}
inline bool validStarPadPath(const std::string& path) {
    if (!validWorkshopArchivePath(path, true)) return false;
    return path == "wiiu/apps/AchievementCentreGX2.wuhb" ||
        path == "wiiu/environments/aroma/plugins/AchievementPlugin.wps" ||
        path.rfind("wiiu/achievements/lists/", 0) == 0 ||
        path.rfind("wiiu/achievements/popup/", 0) == 0 ||
        path == "wiiu/achievements/sync/origin.txt";
}
inline WorkshopPlugin pluginForRelease(const WorkshopPlugin& original, const PluginRelease& release) {
    auto plugin = original;
    if (releaseManagedStarPad(plugin)) {
        plugin.managedPaths.clear();
        for (const auto& file : release.files) plugin.managedPaths.push_back(file.archivePath);
    }
    return plugin;
}

inline std::string workshopSdTargetPath(const std::string& path) {
    return validWorkshopArchivePath(path, true) ? "fs:/vol/external01/" + path : std::string{};
}

} // namespace unbound
