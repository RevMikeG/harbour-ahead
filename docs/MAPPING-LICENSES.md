# Private mapping renderer — third-party notices

Ahead is GPL-3.0-or-later. The ARM64 package uses separate, dynamically loaded mapping components:

* Mapbox GL QML 3.2.1, upstream https://github.com/rinigus/mapbox-gl-qml — GNU LGPL version 3; retain upstream copyright notices.
* QMapLibre 3.0.0+git2 (MapLibre GL Native Qt implementation), with its upstream and bundled dependency licences; refer to the exact source package for the full licence inventory.

The local build uses Chum Sailfish 5.0 aarch64 packages mapboxgl-qml-3.2.1-1.8.1.bso and qmaplibregl-3.0.0+git2-1.8.1.bso. Ahead modifies the plugin RUNPATH to $ORIGIN/../../lib and changes the gesture component QtPositioning import from 5.3 to 5.4. The preparation script documents these changes.

Recipients may modify and replace the private libraries with compatible builds; no additional restrictions on reverse engineering for debugging those modifications are imposed by Ahead. The source of Ahead and the packaging scripts are available from https://github.com/RevMikeG/harbour-ahead.

Before binary publication, provide exact corresponding source packages (including patches, build scripts and any required vendored sources), all upstream licence and copyright notices, and the applicable GPL/LGPL texts alongside the RPM. Include the notices in private-map/licenses/ before building. The source archive must be available without charge from the same release. Do not substitute arbitrary upstream HEAD snapshots for the sources of the binary packages.
