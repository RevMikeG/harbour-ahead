.pragma library

// Only actual result positions are plotted. Group coincident points without
// losing any of their associated places.
function group(places) {
    var groups = []
    var byPosition = {}
    for (var i = 0; places && i < places.length; ++i) {
        var p = places[i]
        if (!p || typeof p.lat !== "number" || typeof p.lng !== "number" ||
                !isFinite(p.lat) || !isFinite(p.lng) ||
                Math.abs(p.lat) > 85.05112878 || Math.abs(p.lng) > 180)
            continue
        var key = p.lat.toFixed(6) + ":" + p.lng.toFixed(6)
        var existing = byPosition[key]
        if (existing !== undefined)
            groups[existing].places.push(p)
        else {
            byPosition[key] = groups.length
            groups.push({lat: p.lat, lng: p.lng, places: [p]})
        }
    }
    return groups
}
