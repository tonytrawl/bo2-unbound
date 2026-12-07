# Build Unbound HQ

This is the Wii U / Aroma app. The public source and build assets are in `tonytrawl/bo2-unbound`.

## Docker build

The Dockerfile specifies the devkitPro image version and pinned libmocha/librpxloader artifacts.

```sh
git clone https://github.com/tonytrawl/bo2-unbound.git
cd bo2-unbound
docker build -t unbound-hq-builder .
docker run --rm -v "${PWD}:/project" unbound-hq-builder make -j6
```

The build produces `Unbound-HQ.wuhb`. Install it at `sd:/wiiu/apps/Unbound-HQ/Unbound-HQ.wuhb`.

For a local toolchain, install devkitPro's `wiiu-dev` and `wiiu-portlibs`, libmocha and librpxloader, then run `make`. Python 3 prepares the runtime content. The committed `content/` and `data/` directories contain build assets.

## Host verification

With the devkitPro build environment available, native checks also require a C++20 compiler, Python 3, pkg-config, SDL2/SDL2_image/SDL2_ttf, libzip and libcurl development libraries.

```sh
make test
make test-zip
make test-curl
python3 tests/install_flow_source_tests.py
python3 tests/sd_package_flow_tests.py
python3 tests/map_publisher_tests.py
```

`tools/render_catalogs.cpp` captures the current map-pack picker, Workshop categories, filters, search keyboard and ZIP browser from the real SDL UI and checks their touch targets. `tools/render_v1.cpp` also covers the home and install screens. The native renderer needs the logging-only `tests/fake_audio/coreinit/debug.h` shim without its fake SDL headers, and a runtime `fs:/vol/content` symlink to `content/`. Use a Wii U for final hardware testing.

The application source is licensed under GNU GPLv3, version 3 only; see [LICENSE](../LICENSE) and [NOTICE](../NOTICE). Preserve copyright and author notices, mark modified versions and their change dates, and provide corresponding source when distributing binaries under GPLv3. Bundled fonts, icons and other third-party material retain their own license/attribution files. Earlier MIT releases retain their original license, preserved in [the legacy notice](../LICENSES/MIT-legacy.txt).
