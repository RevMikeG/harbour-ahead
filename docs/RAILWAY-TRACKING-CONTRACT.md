# Darwin board to TRUST journey handoff

Ahead 1.2.4-7 accepts an optional railway_tracking object on each service returned by the existing /v1/rail/live-board endpoint. No new endpoint or authentication mechanism is required.

Example (synthetic values):

```json
{
  "status": "matched",
  "method": "unique_schedule_activation",
  "darwin_service_id": "EXAMPLE",
  "station_crs": "SKI",
  "direction": "departures",
  "scheduled_time": "2026-12-16T15:20:00+00:00",
  "train_id": "092H19MA16",
  "operating_date": "2026-12-16"
}
```

The object must repeat the selected Darwin service ID, station CRS, direction and exact scheduled_time string. The operating date is the TRUST activation operating date, not the board calendar date; overnight services may start on the preceding day. The train_id must be a ten-character uppercase alphanumeric TRUST identity. The client checks the fields and offers Track this train on the service details page only when the metadata is present and valid. It opens the existing railway journey page without replacing Darwin's passenger information.

The backend must not emit a matched object unless a unique compatible timetable and activation have been established using the booked station event, direction, date, origin/destination and calling-point evidence. Do not decode opaque Darwin service IDs as TRUST IDs, treat RSID as a unique identity, or infer a match from a nearest departure alone. Reject ambiguous, cancelled, split/join, diverted or unresolved services conservatively. Missing or rejected metadata leaves the ordinary board and calling points functional. Refresh may remove the handoff if the evidence changes.

Backend matching and live verification are not implemented by this client commit. Test both directions, overnight services, duplicate candidates, unactivated trains, cancellation and fallback before enabling the backend field. The map is a later stage; TRUST timing-point reports are not continuous GPS positions.
