# Building Ahead from source

Ahead targets aarch64 Sailfish OS devices using Qt 5.

Install the [Sailfish OS SDK](https://sailfishos.org/wiki/Application_SDK) and an ARM64 build target. The commands below use SailfishOS-5.1.0.11-aarch64.

```bash
git clone --branch development https://github.com/RevMikeG/harbour-ahead.git
cd harbour-ahead
bash tools/prepare-private-map.sh
sfdk -c target=SailfishOS-5.1.0.11-aarch64 -c no-fix-version build
```

The mapping preparation script requires curl, rpm2cpio, cpio and patchelf on the Linux host. It stages pinned Mapbox GL QML 3.2.1 and QMapLibre 3.0.0+git2 packages in the ignored `private-map/` directory. Verify corresponding source availability and include all required licence notices before redistributing binaries.

Validate the resulting application RPM using `sfdk -c target=SailfishOS-5.1.0.11-aarch64 check <rpm-path>`. The bundled mapping plugin uses deprecated OpenSSL 1.1. SDK validation does not constitute Jolla Store approval.

The RPM spec runs the C++ test suite during packaging. A separate fixtures RPM is produced for development, not normal navigation.

## Developer flags

- `--fixtures`: local sample API responses.
- `--dev-screen=<name>`: open a development screen.
- `--dev-grab=<path.png>`: capture a screenshot and exit.
- `--dev-dark` / `--dev-light`: force appearance.

Fixture mode is not intended for real journeys.

## Road-alert data packs

- `tools/signpacks/build_pack.py <extract.osm.pbf> <out.drsp>`: build warning packs using Python and osmium.
- `tools/signpacks/build_limits.py`: generate corresponding speed-limit data.
- `tools/signpacks/test_build_*.py`: pack tests.
- `.github/workflows/signpacks.yml`: generation and publication workflow.
