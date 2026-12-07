#include "workshop_bundle.hpp"
#include "plugin_policy.hpp"
#include "sha256.hpp"
#include <zip.h>
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <unordered_map>

using namespace unbound;
static std::string read(const char* path) {
    std::ifstream file(path, std::ios::binary);
    assert(file);
    return {std::istreambuf_iterator<char>(file), {}};
}
int main(int argc, char** argv) {
    assert(argc == 1 || argc == 2);
    const auto catalog = read("content/catalogs/starpad-catalog.txt");
    const auto feed = read("content/catalogs/starpad-release.txt");
    std::vector<std::string> errors;
    const auto items = parsePluginCatalog(catalog, &errors);
    assert(errors.empty() && items.size() == 1);
    const auto& app = items.front();
    assert(app.key == "STARPAD" && app.appBundle && !app.managedPaths.empty());
    assert(app.creator == "Priception" && app.description.find("Connect to StarHub") != std::string::npos);
    assert(!shouldCheckPluginUpdateAtStartup(app, false));
    assert(shouldCheckPluginUpdateAtStartup(app, true));
    PluginRelease release;
    assert(parsePluginRelease(feed, app, release, &errors) && errors.empty());
    assert(!release.version.empty() && !release.files.empty());
    assert(release.compressedBytes > 0 && release.compressedBytes <= workshopArchiveByteLimit(app));
    for (const auto& file : release.files) {
        const auto& path = file.archivePath;
        assert(validWorkshopArchivePath(path, true));
        assert(workshopSdTargetPath(path) == "fs:/vol/external01/" + path);
        assert(path.rfind("usr/title/", 0) != 0);
    }
    for (const char* path : {"../wiiu/apps/Test.wuhb", "wiiu/apps/../Test.wuhb",
            "wiiu/apps/Unbound-HQ/Unbound-HQ.wuhb", "wiiu/apps/UNBOUND-HQ.wuhb",
            "wiiu/apps/bo2-unbound-HQ.wuhb", "wiiu/achievements/users/profile.dat",
            "wiiu/achievements/lists/../../users/profile.txt", "wiiu/environments/aroma/config.ini",
            "storage_mlc01/usr/title/0005000e/1010cf00/code/game.rpl"}) {
        assert(!validWorkshopArchivePath(path, true));
        assert(workshopSdTargetPath(path).empty());
    }
    auto invalidCatalog = catalog;
    invalidCatalog.replace(0, 3, "PLUGIN");
    errors.clear();
    assert(parsePluginCatalog(invalidCatalog, &errors).empty() && !errors.empty());
    auto missing = app;
    missing.managedPaths.pop_back();
    assert(parsePluginRelease(feed, missing, release)); // Release file list is authoritative for StarPad.
    auto duplicate = feed + "FILE|" + release.files.front().archivePath + "|" + std::string(64, 'a') + "|1\n";
    assert(!parsePluginRelease(duplicate, app, release));
    auto tampered = feed + "FILE|wiiu/apps/Unbound-HQ.wuhb|" + std::string(64, 'a') + "|1\n";
    assert(!parsePluginRelease(tampered, app, release));
    assert(parsePluginRelease(feed, app, release));
    if (argc == 1) {
        std::cout << "Workshop app-bundle parsing, limits, unsafe paths and startup policy passed\n";
        return 0;
    }
    std::unordered_map<std::string, PluginFile> expected;
    for (const auto& file : release.files) expected.emplace(file.archivePath, file);
    int code = 0;
    auto* zip = zip_open(argv[1], ZIP_RDONLY, &code);
    assert(zip);
    std::uint64_t bytes = 0;
    char buffer[65536];
    for (zip_uint64_t i = 0; i < static_cast<zip_uint64_t>(zip_get_num_entries(zip, 0)); ++i) {
        zip_stat_t info{};
        assert(zip_stat_index(zip, i, 0, &info) == 0);
        const std::string name = info.name;
        if (!name.empty() && name.back() == '/') continue;
        const auto found = expected.find(name);
        assert(found != expected.end() && found->second.bytes == info.size);
        auto* file = zip_fopen_index(zip, i, 0);
        assert(file);
        Sha256 hash;
        for (;;) {
            const auto count = zip_fread(file, buffer, sizeof buffer);
            assert(count >= 0);
            if (!count) break;
            hash.update(buffer, static_cast<std::size_t>(count));
            bytes += count;
        }
        assert(zip_fclose(file) == 0 && hash.finish() == found->second.sha256);
        expected.erase(found);
    }
    assert(zip_close(zip) == 0 && expected.empty());
    assert(bytes > 0 && bytes <= workshopExpandedByteLimit(app));
    std::cout << "StarPad: all publisher ZIP files, hashes, SD destinations, exact allowlists, unsafe paths and opt-in startup updates passed\n";
}
