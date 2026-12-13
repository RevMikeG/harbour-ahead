# Ahead 1.1.0

## What's new

- Plan driving journeys with up to five intermediate stops.
- Add, remove, skip or reorder stops and change your destination during navigation.
- Choose journey points directly on the map or from saved places.
- Discover EV charging stations nearby, near your destination or along your route.
- Filter chargers by connector, charging power and network.
- Preview additional driving time and distance before adding a charging stop.
- Enable the EV charging map overlay independently of traffic.
- Enjoy a reorganised Settings page with collapsible sections.
- Passenger confirmation for journey editing while moving, with automatic expiry after ten seconds.

## Getting started

Install the aarch64 RPM. Existing stable 1.0.0 users can upgrade without resetting preferences. For EV charging, obtain your own Open Charge Map API key and enter it under Settings → EV charging. Charging data is not guaranteed live; verify compatibility and availability before travelling.

## Acknowledgements

Charging information is provided by Open Charge Map and its data contributors, under the individual licences displayed in station details. See the project’s credits and licences for upstream acknowledgements.

See the README for service requirements, credits and licences, and the building guide for source build instructions.

## Release checks

RC1 passed all 21 reported acceptance checks, including automated tests and Harbour validation. The final stable package must be rebuilt and validated before publication. Publish corresponding application and mapping source and required third-party licence notices with the binary.
