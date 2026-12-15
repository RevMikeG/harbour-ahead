# Building Ahead from source

Ahead targets 64-bit ARM Sailfish OS devices using Qt 5. The following instructions use the SailfishOS-5.1.0.11-aarch64 SDK target.

## Requirements

- A Linux build host with Git, curl, rpm2cpio, cpio, patchelf and tar.
- The [Sailfish OS SDK](https://sailfishos.org/wiki/Application_SDK), with the SailfishOS-5.1.0.11-aarch64 target installed and the build engine available.
- The Ahead application source and matching mapping-source archive from the same release.

## Prepare the source

Extract the application source archive in a new working directory, then enter the extracted source directory containing `harbour-ahead.pro` and `rpm/harbour-ahead.spec`.

For a Git checkout, select the release revision rather than an unrelated development branch. The application source includes the pinned PicoTTS sources and voice assets.

Check the release version:

```bash
cat src/AppVersion.h
grep '^VERSION =' harbour-ahead.pro
grep -E '^(Version|Release):' rpm/harbour-ahead.spec
```

For Ahead 1.2.3-1 these identify version 1.2.3 and RPM release 1.

## Prepare the mapping engine

```bash
bash tools/prepare-private-map.sh
```

This stages the pinned Chum aarch64 Mapbox GL QML 3.2.1 and QMapLibre 3.0.0+git2 binaries in `private-map/`, adjusts the private plugin RUNPATH and updates the QtPositioning import.

The script depends on the availability of the pinned Chum packages. If they are unavailable, obtain the exact matching packages or rebuild the corresponding renderer sources using their upstream build instructions. Do not silently substitute newer versions.

Before distributing a rebuilt RPM, populate `private-map/licenses/` with the applicable upstream licence and copyright notices from the matching mapping sources. Retain the complete corresponding source, upstream packaging and patches, including required vendored sources. See [mapping licence requirements](MAPPING-LICENSES.md).

Confirm the required files are present:

```bash
test -s private-map/lib/libQMapLibre.so.3
test -s private-map/qml/MapboxMap/qmldir
test -s private-map/qml/MapboxMap/MapboxMapGestureArea.qml
test -s private-map/qml/MapboxMap/libqmlmapboxglplugin.so
test -s third_party/picotts/lib/picoapi.h
test -s assets/picotts/voices/en-GB_kh0_sg.bin
test -s assets/picotts/voices/en-GB_ta.bin
```

## Build the RPM

From the source directory:

```bash
sfdk -c target=SailfishOS-5.1.0.11-aarch64 -c no-fix-version build
```

The application RPM is produced under `RPMS/`. The separate fixtures RPM is intended for development and is not required for ordinary navigation.

```bash
sfdk -c target=SailfishOS-5.1.0.11-aarch64 check RPMS/harbour-ahead-1.2.3-1.aarch64.rpm
```

The bundled mapping plugin depends on deprecated OpenSSL 1.1. Private library packaging may produce RPM lint diagnostics. SDK validation is not equivalent to Jolla Store approval.

## Developer options

- `--fixtures`: local sample API responses.
- `--dev-screen=<name>`: open a development screen.
- `--dev-grab=<path.png>`: capture a screenshot and exit.
- `--dev-dark` / `--dev-light`: force appearance.

Fixture mode is not intended for real journeys.

## Road-alert data packs

The `tools/signpacks/` directory contains the road-data generation tooling. The published data packs are derived from OpenStreetMap extracts and remain subject to the applicable data licences.
