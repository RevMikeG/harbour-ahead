.pragma library

// Formatting helpers shared by the WeGo-style screens. Plain ES5 (Qt 5.6 JS engine).

// HERE's transit line colors sometimes come back already "#"-prefixed and
// sometimes bare, so a caller that always prepends "#" itself can end up with
// "##rrggbb", which QML's color parser rejects and silently renders as black.
function hexColor(hex, fallback) {
    if (!hex) return fallback;
    return hex.charAt(0) === "#" ? hex : ("#" + hex);
}

function duration(seconds) {
    seconds = seconds || 0;
    var mins = Math.round(seconds / 60);
    if (mins < 1) return "1 min";
    var h = Math.floor(mins / 60);
    var m = mins % 60;
    if (h <= 0) return m + " min";
    if (m === 0) return h + " h";
    return h + " h " + m + " min";
}

function distance(meters, units) {
    meters = meters || 0;
    if (units === "imperial") {
        var feet = meters * 3.28084;
        if (feet < 528) return Math.round(feet) + " ft";
        var miles = feet / 5280;
        return (miles < 10 ? miles.toFixed(1) : Math.round(miles)) + " mi";
    }
    if (meters < 1000) return Math.round(meters) + " m";
    var km = meters / 1000;
    return (km < 10 ? km.toFixed(1) : Math.round(km)) + " km";
}

function delayText(delaySeconds) {
    if (delaySeconds === undefined || delaySeconds === null || delaySeconds < 0)
        return "";
    if (delaySeconds < 60) return qsTranslate("Fmt", "on time");
    return "+" + Math.round(delaySeconds / 60) + " min";
}

function isLate(delaySeconds) {
    return delaySeconds !== undefined && delaySeconds !== null && delaySeconds >= 60;
}

function modeLabel(mode) {
    switch (mode) {
    case "car": return qsTranslate("Fmt", "Drive");
    case "transit": return qsTranslate("Fmt", "Transit");
    case "pedestrian": return qsTranslate("Fmt", "Walk");
    case "bicycle": return qsTranslate("Fmt", "Bike");
    default: return mode || "";
    }
}

function modeIcon(mode) {
    switch (mode) {
    case "car": return "directions_car";
    case "transit": return "directions_transit";
    case "pedestrian": return "directions_walk";
    case "bicycle": return "directions_bike";
    default: return "directions";
    }
}

function transitLabel(transportMode) {
    switch (transportMode) {
    case "highSpeedTrain":
    case "intercityTrain":
    case "regionalTrain":
    case "cityTrain":
    case "railShuttle": return qsTranslate("Fmt", "Train");
    case "lightRail": return qsTranslate("Fmt", "Tram");
    case "subway": return qsTranslate("Fmt", "Subway");
    case "bus":
    case "busRapid": return qsTranslate("Fmt", "Bus");
    case "ferry": return qsTranslate("Fmt", "Ferry");
    default: return qsTranslate("Fmt", "Transit");
    }
}

function transitIcon(transportMode) {
    switch (transportMode) {
    case "highSpeedTrain":
    case "intercityTrain":
    case "regionalTrain":
    case "cityTrain":
    case "railShuttle": return "train";
    case "lightRail": return "tram";
    case "subway": return "subway";
    case "bus":
    case "busRapid": return "directions_bus";
    case "ferry": return "directions_boat";
    default: return "directions_transit";
    }
}

// Mirror the known bundled glyphs rather than depending on additional font glyphs.
function turnSymbol(action, direction, guidance) {
    guidance = guidance || {};
    var left = direction === "left" || direction === "slightLeft" || direction === "sharpLeft";
    var right = direction === "right" || direction === "slightRight" || direction === "sharpRight";
    var name = "straight", mirror = false;
    switch (action) {
    case "depart": name = "trip_origin"; break;
    case "arrive": name = "flag"; break;
    case "continue":
    case "roundaboutPass": break;
    case "uTurn":
        name = "u_turn_left"; mirror = right; break;
    case "fork":
        name = left ? "fork_left" : right ? "fork_right" : "warning"; break;
    case "roundaboutEnter":
    case "roundaboutExit":
        name = "roundabout_right";
        mirror = guidance.roundaboutClockwise === true;
        break;
    case "exit":
        name = left || right ? "ramp_right" : "warning"; mirror = left; break;
    case "rampProceed":
    case "ramp":
        name = left || right ? "ramp_right" : "straight"; mirror = left; break;
    case "turn":
        switch (direction) {
        case "left": name = "turn_left"; break;
        case "right": name = "turn_right"; break;
        case "slightLeft": name = "turn_slight_left"; break;
        case "slightRight": name = "turn_slight_right"; break;
        case "sharpLeft": name = "turn_sharp_left"; break;
        case "sharpRight": name = "turn_sharp_right"; break;
        }
        break;
    }
    return {name: name, mirror: mirror};
}

function turnIcon(action, direction) {
    return turnSymbol(action, direction).name;
}

// HERE's actions carry no road class, so motorway manoeuvres are recognised
// from the action type (ramp / exit) and from the road named in the text
// ("... onto A100 (Stadtring)", "... take exit 10 toward Potsdam onto A115").
// Returns {highway, ref, exitNo, toward}.
function roadSign(action, instruction, guidance) {
    var text = (instruction || "").split(/\.\s/)[0]
    var ref = ""
    var m = /\b(?:onto|on)\s+((?:[AEM]\s?\d{1,3}|I-\d{1,3}|BAB\s?\d{1,3})(?:-[A-Z0-9]+)?)\b/.exec(text)
    if (m)
        ref = m[1].replace(/\s+/, "").replace(/^BAB/, "A")
    var named = /\b(motorway|freeway|highway|interstate|autobahn|expressway|autoroute|autostrada|autopista|autovia)\b/i.test(text)
    var exitNo = ""
    m = /\bexit\s+([0-9]+[A-Za-z]?)\b/i.exec(text)
    if (m && action === "exit")
        exitNo = m[1]
    var toward = ""
    var junctionName = ""
    var explicitSignDestinations = false
    m = /\btowards?\s+(.+?)(?:\s+onto\s|$)/i.exec(text)
    if (m)
        toward = m[1].split("/").slice(0, 2).join(" · ")
    if (guidance) {
        ref = guidance.ref || ref
        exitNo = guidance.exitNo || exitNo
        toward = guidance.destinations || toward
        junctionName = guidance.junctionName || ""
        explicitSignDestinations = guidance.explicitSignDestinations === true
        if (guidance.highway !== undefined)
            return { highway: guidance.highway || action === "exit" || action === "ramp", ref: ref, exitNo: exitNo, toward: toward, junctionName: junctionName, explicitSignDestinations: explicitSignDestinations }
    }
    return {
        highway: action === "ramp" || action === "exit" || ref.length > 0 || named,
        ref: ref, exitNo: exitNo, toward: toward, junctionName: junctionName, explicitSignDestinations: explicitSignDestinations
    }
}

function distanceMeters(o) {
    return o && o.distance !== undefined ? o.distance : -1;
}

// Country name for an ISO 3166 alpha-3 code as HERE reports it (the codes
// seen on European toll routes); unknown codes are shown as they are.
var COUNTRIES = {
    ALB: "Albania", AND: "Andorra", AUT: "Austria", BEL: "Belgium", BGR: "Bulgaria", BIH: "Bosnia and Herzegovina",
    BLR: "Belarus", CHE: "Switzerland", CYP: "Cyprus", CZE: "Czechia", DEU: "Germany", DNK: "Denmark",
    ESP: "Spain", EST: "Estonia", FIN: "Finland", FRA: "France", GBR: "United Kingdom", GEO: "Georgia",
    GRC: "Greece", HRV: "Croatia", HUN: "Hungary", IRL: "Ireland", ISL: "Iceland", ITA: "Italy",
    LIE: "Liechtenstein", LTU: "Lithuania", LUX: "Luxembourg", LVA: "Latvia", MCO: "Monaco", MDA: "Moldova",
    MKD: "North Macedonia", MLT: "Malta", MNE: "Montenegro", NLD: "Netherlands", NOR: "Norway", POL: "Poland",
    PRT: "Portugal", ROU: "Romania", RUS: "Russia", SMR: "San Marino", SRB: "Serbia", SVK: "Slovakia",
    SVN: "Slovenia", SWE: "Sweden", TUR: "Turkey", UKR: "Ukraine", XKX: "Kosovo"
};

function countryName(code) {
    return COUNTRIES[code] || code;
}

// Shared operator colours and mode-specific fallbacks for maps and badges.
function transitServiceColor(leg) {
    leg = leg || {};
    var mode = leg.transportMode || "";
    if (leg.type === "pedestrian" || mode === "pedestrian") return "#687783";
    var supplied = String(leg.lineColor || "").replace(/^#/, "").toUpperCase();
    if (/^[0-9A-F]{6}$/.test(supplied) && supplied !== "FFFFFF" && supplied !== "000000") {
        // Avoid almost-white route lines that disappear into the map outline.
        var r=parseInt(supplied.slice(0,2),16), g=parseInt(supplied.slice(2,4),16), b=parseInt(supplied.slice(4,6),16);
        if (Math.min(r,g,b)<225) return "#"+supplied;
    }
    switch (mode) {
    case "highSpeedTrain": case "intercityTrain": case "regionalTrain":
    case "cityTrain": case "railShuttle": return "#0072B2";
    case "bus": case "busRapid": return "#00856A";
    case "lightRail": return "#B65A00";
    case "subway": return "#7952A3";
    case "ferry": return "#087F91";
    default: return "#526A88";
    }
}

function transitLegColors(legs) {
    var palette=["#0072B2","#D55E00","#00856A","#A34B84","#6A51A3","#9A6800"];
    var result=[], previous="", previousTrip="";
    for (var i=0;i<legs.length;++i) {
        var leg=legs[i], color=transitServiceColor(leg);
        if (leg.type!=="pedestrian") {
            var sameVehicle=!!leg.stayOnVehicle || (!!leg.tripId && leg.tripId===previousTrip);
            if (sameVehicle && previous) color=previous;
            else if (color===previous) {
                for (var j=0;j<palette.length;++j) {
                    if (palette[j]!==previous) { color=palette[j]; break; }
                }
            }
            previous=color;
            previousTrip=leg.tripId || "";
        }
        result.push(color);
    }
    return result;
}

function contrastingText(hex) {
    var channels = [parseInt(hex.slice(1,3),16), parseInt(hex.slice(3,5),16), parseInt(hex.slice(5,7),16)];
    for (var i = 0; i < 3; ++i) {
        var c = channels[i] / 255;
        channels[i] = c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4);
    }
    return 0.2126 * channels[0] + 0.7152 * channels[1] + 0.0722 * channels[2] > 0.179 ? "#000000" : "#FFFFFF";
}
