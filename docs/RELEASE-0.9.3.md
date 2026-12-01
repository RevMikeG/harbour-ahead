Ahead 0.9.3 is a maintenance update to the first public beta for Sailfish OS ARM64 (aarch64).

## What's new

- Fixed the native display-blanking request during foreground navigation, including planned driving routes. The display prevention request is retained through GPS loss and rerouting, and normal timeout behaviour is intended to resume when navigation stops or Ahead is minimised.
- The journey bar now shows green for sections with no reported congestion, orange for moderate congestion and red for heavy congestion. Completed sections remain grey. The main map route remains magenta.

- Updated About Ahead with version, component credits, source and support links.

## Installation

Download `harbour-ahead-0.9.3-4.aarch64.rpm` from Assets below. Enable installation of untrusted software in Sailfish OS Settings, then open the RPM and install it. Existing Ahead users can install the update over their current version.

Alternatively, with Developer Mode enabled:

```sh
devel-su rpm -Uvh ~/Downloads/harbour-ahead-0.9.3-4.aarch64.rpm
```

Built for the Sailfish OS 5.1.0.11 ARM64 SDK target. The mapping engine is included; no separate Chum installation is required. A HERE API key is required for HERE services; a TomTom key is optional. See the [README](https://github.com/RevMikeG/harbour-ahead) for details.

## Beta limitations

This is beta software. Green on the journey bar means no reported congestion, not a guarantee of clear roads. Speed limits, camera locations and navigation guidance can be incorrect; always follow road signs and traffic regulations. Internet access is normally needed for map tiles, search and routing. The mapping plugin uses deprecated OpenSSL 1.1. This is not a Jolla Store listing.

## Roadmap

- 1.0: First stable release.
- 1.1: Live public transport information, including delays.
- 1.2: Downloadable regional OpenStreetMap-based maps.
- 2.0: Fully offline routing and navigation.

## Feedback and licences

Report bugs at https://github.com/RevMikeG/harbour-ahead/issues. Include your device, OS version and app version; remove API keys and personal location details from logs.

Ahead is GPL-3.0-or-later, based on Driver by defecador. Third-party licence notices are included in the RPM. The mapping source TAR is provided for developers and source availability; it is not needed to install Ahead. SHA256SUMS.txt provides download integrity checksums.
