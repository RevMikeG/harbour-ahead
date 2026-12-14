# Ahead 1.2.2

*Plan your journey. Explore your route. Find your way.*

Ahead 1.2.2 brings an expanded public transport experience, flexible driving journeys and a redesigned native Sailfish interface together in one navigation application.

## Native Sailfish experience

- Ambience-aware pages, native swipe-back navigation, pulley menus and context menus.
- Redesigned journey planner, place details, charging search, route details and settings.
- Active cover for convenient journey information.
- Interactive route previews with a glowing swipe-back indicator on the banner, leaving the map free to pan and zoom.

## Public transport

- Plan journeys by departure or arrival time and select preferred transport modes.
- Explore earlier and later journeys and walking connections.
- Search for stops, save favourites and view departure and arrival boards.
- Open service details, calling points, accessibility information and route maps.
- Follow public transport journeys with guidance and approaching-stop notifications.
- Live information where supplied by transport data providers; scheduled information otherwise.

## Driving and EV charging

- Plan driving routes with up to five intermediate stops.
- Add, skip, reorder or remove stops and change destinations during guidance, with passenger confirmation and GPS safeguards.
- Search for EV charging stations nearby, at the destination or along a route.
- Filter charging stations by network, connector and minimum power and preview driving detours.
- HERE and TomTom routing and traffic, automatic recalculation, offline spoken guidance and road alerts.
- Optional custom traffic server support, including authorised private National Highways information where configured.

## Installation and configuration

This release is packaged for aarch64 Sailfish OS devices using the Sailfish OS 5.1.0.11 SDK target. Install the main `harbour-ahead-1.2.2-3.aarch64.rpm` package. Existing installations can be upgraded directly.

Configure the appropriate service API keys in Settings. The default vector maps and Transitous public transport services do not require personal API keys. HERE, TomTom and Open Charge Map services require the corresponding credentials when used.

Ahead is primarily an online navigation application. Offline speech and downloaded road-alert data remain available without connectivity. Transport information, traffic and charging availability depend on provider coverage and data freshness.

## Downloads and documentation

The release includes the application RPM, matching application source, corresponding mapping renderer source and SHA256 checksums.

See the [README](../README.md) for features and configuration, [build instructions](BUILDING.md) for compiling from source, and [licence information](../COPYRIGHT) for legal notices.

Ahead is licensed under GPL-3.0-or-later. Third-party services and datasets remain subject to their respective licences and terms.
