Ahead 0.9.4 is a public beta update for Sailfish OS ARM64 (aarch64).

## What's new

- Selectable interface language: English (UK or US), German, French, Spanish and Italian, or the system language. Restart Ahead after changing the setting.
- The selected language also controls routing requests and bundled offline PicoTTS speech. English variants share the British English interface; voice pronunciation differs. Provider-supplied text and map labels may vary.
- New launcher icon based on the official Sailfish icon geometry, supplied at all four native resolutions.
- Corrected application version reporting.
- Cycling now offers HERE fastest and shortest routes, without the former greenest/Valhalla option. Identical routes may be combined.
- Removed obsolete Valhalla references from route cards, Settings and About Ahead.

## Installation

Download `harbour-ahead-0.9.4-4.aarch64.rpm` from Assets. Enable installation of untrusted software in Sailfish OS Settings, then open the RPM. Existing Ahead users can install the update over their current version.

Alternatively, with Developer Mode enabled:

```sh
devel-su rpm -Uvh ~/Downloads/harbour-ahead-0.9.4-4.aarch64.rpm
```

Built for the Sailfish OS 5.1.0.11 ARM64 SDK target. The mapping engine is included; no separate Chum installation is required. A HERE API key is required for HERE services; TomTom is optional. See the [README](https://github.com/RevMikeG/harbour-ahead) for details.

From 0.9.4 onward releases are ARM64 only. The experimental ARMv7 build remains available in the 0.9.3 release.

## Beta limitations

Translations and compatibility across different devices remain under review. Speed limits, camera locations and navigation guidance may be inaccurate; follow road signs and traffic regulations. Internet access is normally required for map tiles, search and routing. Speech synthesis works offline. The bundled mapping plugin uses deprecated OpenSSL 1.1. Harbour SDK validation is not Jolla Store approval.

## Roadmap

- 1.0: First stable ARM64 release and intended Jolla Store submission, following responsive layout and reliability testing.
- 1.1: Live public transport, responsive landscape navigation and experimental automotive display layouts.
- 1.2: Downloadable regional OpenStreetMap-based maps.
- 2.0: Fully offline routing and navigation.

## Feedback and licences

Report bugs at https://github.com/RevMikeG/harbour-ahead/issues. Include device, OS version and app version; remove credentials and personal location details.

Ahead is GPL-3.0-or-later, based on Driver by defecador. Third-party licence notices are included in the RPM. The mapping source TAR is provided for source availability and is not required for installation. SHA256SUMS.txt provides download integrity checksums.
