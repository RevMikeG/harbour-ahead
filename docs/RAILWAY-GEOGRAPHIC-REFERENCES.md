# Railway geographic references

Journey locations may contain an optional coordinates object:

    {"latitude": 53.9, "longitude": -2.0, "source": "naptan", "kind": "station_reference"}

Coordinates are station reference positions, not measured train positions or platform locations. The backend requires exact TIPLOC and unambiguous CRS identity. Unknown and conflicting references are omitted.

The client exposes ordered validated station references through RailwayJourney.mappedStations, preserving timing-point indices and marking the exact last reported timing point only when it has a valid reference. It never substitutes a previous mapped station for an unmapped last reported point. Older cached journeys without coordinates remain usable.

No route geometry or GPS estimates are produced by this contract. The railway map must use separate verified railway network geometry.
