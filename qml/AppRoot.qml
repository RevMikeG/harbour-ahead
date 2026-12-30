import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import QtMultimedia 5.6
import QtPositioning 5.4
import "theme"
import "components"
import "map"
import "map/SearchResultGroups.js" as SearchResultGroups
import "screens"

// Screen-state machine for the whole app: a full-screen map with a draggable
// Home sheet, and a right-sliding ScreenStack for everything else (search,
// place cards, the trip planner, route/transit details, settings...).
Item {
    id: root
    anchors.fill: parent
    property var nativePageStack: null

    // Wide windows (a tablet in landscape) lay the screens out as a left
    // panel beside the map; narrow ones (phone, or half of a split screen)
    // keep the bottom sheet and full-screen pages.
    readonly property bool wide: width >= 840 * M.dp && width > height * 1.1
    readonly property real panelW: Math.min(440 * M.dp, width * 0.42)
    readonly property bool panelHidden: stack.depth === 0
    readonly property real mapLeftInset: wide && !navItem && !panelHidden ? panelW : 0
    onMapLeftInsetChanged: mapView.setMargins(mapLeftInset, 0, 0, 0)

    // Free drive bookkeeping: whether follow-me should come back when the
    // screens on top of the map are closed, and the sheet state to restore
    // when the driving view ends.
    property bool _resumeFollow: false
    property bool _noDataShown: false

    property bool planningActive: false
    property var planningDetails: null
    property bool routeMapPreview: false
    property var routePreviewState: null
    readonly property var routePreviewAlternatives: TripPlanner.selected.provider === "valhalla"
        && TripPlanner.selectedMode === "car" ? (TripPlanner.results.car || []) : []
    readonly property bool compareRoutesOnMap: routePreviewAlternatives.length > 1
    function closeRouteMapPreview(restore) {
        var saved = root.routePreviewState
        root.routePreviewState = null
        root.routeMapPreview = false
        if (restore && root.planningActive && !root.navItem) {
            root.showPlanner()
            if (saved) root.openDetails(saved)
        }
    }
    function openRouteMapPreview() {
        var it=TripPlanner.selected
        if (!root.planningActive || !it.coordinates || it.coordinates.length<2) return
        var page = root.planningDetails
        if (page && root.nativePageStack.currentPage === page) {
            root.routePreviewState = {"savedScroll": page.scrollPosition}
            if (TripPlanner.selectedMode === "transit")
                root.routePreviewState.expandedMap = page.expandedMap
            root.planningDetails = null
            root.returnToMapPage()
        } else if (root.plannerPage) root.returnToMapPage()
        root.routeMapPreview=true
        mapView.setFollowMe(false,false)
        var coords = it.coordinates
        if (root.compareRoutesOnMap) {
            mapView.showRoutes(root.routePreviewAlternatives, TripPlanner.selectedIndex)
            coords = []
            for (var i=0; i<root.routePreviewAlternatives.length; ++i) {
                var points = root.routePreviewAlternatives[i].coordinates
                for (var j=0; j<points.length; ++j) coords.push(points[j])
            }
        } else mapView.showRoutes([it],0)
        mapView.fitInRect(coords,0,M.topInset+88*M.dp,root.width,
            Math.max(80*M.dp,root.height-M.topInset-(root.compareRoutesOnMap ? 265 : 190)*M.dp))
    }

    function meAsPlace() {
        if (mapView.hasFreshFix() || AppTools.fixtures || AppTools.devScreen !== "") {
            return {
                "title": qsTr("Your location"), "address": "",
                "lat": mapView.myLat, "lng": mapView.myLng,
                "navLat": mapView.myLat, "navLng": mapView.myLng
            }
        }
        var saved = AppSettings.lastLocation()
        if (saved.lat !== undefined && saved.lng !== undefined) {
            return {
                "title": qsTr("Last known location"), "address": "",
                "lat": saved.lat, "lng": saved.lng,
                "navLat": saved.lat, "navLng": saved.lng,
                "locationSource": "cached"
            }
        }
        return {"title": qsTr("Waiting for GPS"), "locationSource": "pending"}
    }

    function provisional(place) {
        return place.locationSource === "cached" || place.locationSource === "pending"
    }

    function refreshPlanningLocation() {
        if (!root.planningActive || root.navItem || !mapView.hasFreshFix())
            return
        var fromPending = root.provisional(TripPlanner.from)
        var toPending = root.provisional(TripPlanner.to)
        if (!fromPending && !toPending)
            return
        var live = root.meAsPlace()
        if (fromPending) TripPlanner.from = live
        if (toPending) TripPlanner.to = live
        // An open details page must not start an itinerary being replaced.
        root.closeRouteMapPreview()
        if (root.planningDetails && root.nativePageStack &&
                root.nativePageStack.currentPage === root.planningDetails) {
            root.planningDetails = null
            if (root.plannerPage) root.nativePageStack.pop(root.plannerPage, Silica.PageStackAction.Immediate)
            else root.returnToMapPage()
        }
        TripPlanner.plan()
        if (!root.plannerPage && !root.mapSelectionCallback && !root.searchMapPreview) root.showPlanner()
    }

    property var mapSelectionCallback: null
    property var mapSelectionCancelled: null
    property int mapLabelRequest: 0
    property var mapLabelCallback: null
    property var mapLabelPlace: null
    function lookupMapLabel(place, callback) {
        var revision = stack.revision
        var nav = root.navItem
        root.mapLabelPlace = place
        root.mapLabelCallback = function(p) { if (stack.revision === revision && root.navItem === nav) callback(p) }
        root.mapLabelRequest += 1
        mapLabelTimeout.restart()
        SearchController.reverseForSelection(place.lat,place.lng,root.mapLabelRequest)
    }
    function finishMapLabel(place, request) {
        if (request !== root.mapLabelRequest || !root.mapLabelCallback) return
        mapLabelTimeout.stop()
        var cb = root.mapLabelCallback
        var p = root.mapLabelPlace
        root.mapLabelCallback = null
        root.mapLabelPlace = null
        if (place && place.title) p.title = place.title
        if (place && place.address) p.address = place.address
        cb(p)
    }
    Timer {
        id: mapLabelTimeout
        interval: 2000
        onTriggered: root.finishMapLabel(null,root.mapLabelRequest)
    }
    Connections {
        target: SearchController
        onSelectionReverseFinished: root.finishMapLabel(place,requestId)
    }
    property string mapSelectionTitle: ""
    property bool mapSelectionWasFollowing: false
    function beginMapSelection(label, callback, cancelled) {
        root.mapSelectionCancelled = cancelled || null
        root.mapSelectionTitle = label
        root.mapSelectionWasFollowing = root.navItem ? root.navItem.following : mapView.followMe
        if (root.navItem) {
            root.navItem.following = false
            mapView.setFollowActive(false, 0)
        } else mapView.setFollowMe(false, false)
        root.mapSelectionCallback = callback
    }
    function finishMapSelection(accept, userCancelled) {
        var cb = root.mapSelectionCallback
        var cancel = root.mapSelectionCancelled
        var c = mapView.selectionCenter()
        if (accept && (!c || !c.isValid)) return
        root.mapSelectionCallback = null
        root.mapSelectionCancelled = null
        if (root.navItem && root.mapSelectionWasFollowing) {
            root.navItem.following = true
            mapView.setFollowActive(true, root.navTilt)
        } else if (!root.navItem && root.mapSelectionWasFollowing && !root.planningActive)
            mapView.setFollowMe(true, false)
        if (accept && cb) {
            var p = {"title": qsTr("Dropped pin"), "address": "",
                     "lat": c.latitude, "lng": c.longitude,
                     "navLat": c.latitude, "navLng": c.longitude}
            // Label lookup is optional; no network dependency for selection.
            root.lookupMapLabel(p,cb)
        } else if (!accept && userCancelled && cancel) {
            cancel()
        }
    }
    function applyPlannerPlace(field, place) {
        AppSettings.addRecent(place)
        if (field === "via") {
            if (!TripPlanner.addVia(place)) snackbar.show(qsTr("Unable to add intermediate stop."), "", 4000)
            return
        }
        if (field === "from") TripPlanner.from = place
        else TripPlanner.to = place
        TripPlanner.plan()
    }
    function openChargingSearch(callback, active, destination, field) {
        var near = mapView.hasFreshFix() ? root.meAsPlace() : null
        if (!near && !active) {
            var c = mapView.selectionCenter()
            if (c && c.isValid) near = {"lat": c.latitude, "lng": c.longitude, "title": qsTr("Map centre")}
        }
        if (!root.nativePageStack) return
        var page = root.nativePageStack.push(Qt.resolvedUrl("screens/ChargingSearch.qml"),
                              {"nearPlace": near, "destination": destination || null,
                               "viaPreview": field === "via", "activeJourney": active,
                               "currentOrigin": function() { return mapView.hasFreshFix() && !mapView.gpsStale ? root.meAsPlace() : null },
                               "routeCoordinates": active ? Navigator.remainingRouteCoordinates() :
                                  (root.planningActive && TripPlanner.selectedMode === "car" ? (TripPlanner.selected.coordinates || []) : [])})
        if (!page) return
        page.closed.connect(function() {
            ChargingStations.clear()
            if (root.nativePageStack.currentPage === page) root.nativePageStack.pop()
        })
        page.placeChosen.connect(function(place) {
            ChargingStations.clear()
            // The search callback returns to the shared map in one operation.
            callback(place)
        })
    }

    // All native searches return to the original map page before applying a
    // result. Map selection temporarily leaves the native search and restores
    // it with the same options and query if the user cancels.
    function returnToMapPage() {
        if (!root.nativePageStack) return
        if (root.plannerPage) {
            root.plannerScroll=root.plannerPage.scrollPosition
            root.plannerPage.preserveJourney=true
            root.plannerPage=null
        }
        if (root.nativePageStack.currentPage !== root.parent)
            root.nativePageStack.pop(root.parent, Silica.PageStackAction.Immediate)
    }

    function openNativeSearch(options, chosen, charging, mapLabel, manager) {
        if (!root.nativePageStack) return
        options = options || {}
        // Use the visible map centre, including when GPS has not fixed yet.
        var center = mapView.selectionCenter()
        options.allowResultsMap = !root.navItem && !mapView.freeDriving
        options.nearbyLat = center && center.isValid ? center.latitude : NaN
        options.nearbyLng = center && center.isValid ? center.longitude : NaN
        var page = root.nativePageStack.push(Qt.resolvedUrl("screens/SearchScreen.qml"), options)
        if (!page) return
        var commit = function(place) {
            if (manager && root.journeyManagerPage === manager) {
                chosen(place)
                root.nativePageStack.pop(manager, Silica.PageStackAction.Immediate)
            } else {
                root.returnToMapPage()
                chosen(place)
            }
        }
        page.placeChosen.connect(commit)
        page.resultsMapRequested.connect(function(places, scrollPosition) {
            if (root.nativePageStack.currentPage !== page || root.navItem || mapView.freeDriving) return
            var query = SearchController.query
            options.savedResultScroll = scrollPosition
            root.openSearchResultsMap(places, commit, function() {
                if (root.planningActive) root.showPlanner()
                if (SearchController.query !== query) SearchController.query = query
                root.openNativeSearch(options, chosen, charging, mapLabel, manager)
            }, options.showSavedPlaces === true)
        })
        page.closed.connect(function() {
            if (root.nativePageStack.currentPage === page) root.nativePageStack.pop()
        })
        if (charging) page.chargingRequested.connect(function() { charging(commit) })
        if (mapLabel) page.mapSelectionRequested.connect(function() {
            var query = SearchController.query
            root.returnToMapPage()
            if (manager) {
                root.journeyManagerPage=null
                Navigator.clearJourneyPassenger()
                root.beginMapSelection(mapLabel, function(place) {
                    // A new manager requires fresh passenger confirmation.
                    root.openJourneyManager(place)
                }, function() { root.openJourneyManager() })
            } else root.beginMapSelection(mapLabel, chosen, function() {
                SearchController.query = query
                root.openNativeSearch(options, chosen, charging, mapLabel)
            })
        })
    }

    property var searchMapState: null
    readonly property bool searchMapPreview: searchMapState !== null
    property int searchMapGroup: -1
    property int searchMapItem: 0
    readonly property var searchMapSelected: searchMapState && searchMapGroup >= 0
        ? searchMapState.groups[searchMapGroup].places[searchMapItem] : null
    readonly property int searchMapCount: searchMapState ? searchMapState.count : 0

    function openSearchResultsMap(places, commit, restore, selecting) {
        if (root.searchMapPreview || root.navItem || mapView.freeDriving || root.mapSelectionCallback) return
        var groups = SearchResultGroups.group(places)
        if (!groups.length || !mapView.showSearchResults(groups)) {
            snackbar.show(qsTr("No mappable search results."), "", 4000)
            return
        }
        var count = 0
        var coordinates = []
        for (var i = 0; i < groups.length; ++i) {
            count += groups[i].places.length
            coordinates.push(QtPositioning.coordinate(groups[i].lat, groups[i].lng))
        }
        root.searchMapGroup = -1
        root.searchMapItem = 0
        root.searchMapState = {"groups":groups, "count":count, "coordinates":coordinates,
            "commit":commit, "restore":restore, "selecting":selecting,
            "center":mapView.selectionCenter(), "zoom":mapView.mapZoomLevel, "wasFollowing":mapView.followMe}
        mapView.setFollowMe(false,false)
        root.returnToMapPage()
        root.fitSearchMap()
    }

    function fitSearchMap() {
        if (!root.searchMapPreview) return
        var coordinates = root.searchMapState.coordinates
        var minLng = 180, maxLng = -180, minLat = 90, maxLat = -90
        for (var i = 0; i < coordinates.length; ++i) {
            minLng = Math.min(minLng, coordinates[i].longitude)
            maxLng = Math.max(maxLng, coordinates[i].longitude)
            minLat = Math.min(minLat, coordinates[i].latitude)
            maxLat = Math.max(maxLat, coordinates[i].latitude)
        }
        var top = M.topInset + 90*M.dp
        var usable = root.height - top - 210*M.dp
        // The existing rect fit is ideal for a city. Use the renderer's
        // regular fit for widely separated or antimeridian-spanning results.
        if (usable >= 80*M.dp && maxLng-minLng < 60 && maxLat-minLat < 40)
            mapView.fitInRect(coordinates, 0, top, root.width, usable)
        else
            mapView.fitCoordinates(coordinates, false)
    }

    function selectSearchMapMarker(index) {
        if (!root.searchMapPreview || index < 0 || index >= root.searchMapState.groups.length) return
        var group = root.searchMapState.groups[index]
        root.searchMapItem = root.searchMapGroup === index ? (root.searchMapItem + 1) % group.places.length : 0
        root.searchMapGroup = index
    }

    function closeSearchResultsMap(restore, place) {
        var saved = root.searchMapState
        if (!saved) return
        // Clear selection before its group array becomes unavailable.
        root.searchMapGroup = -1
        root.searchMapItem = 0
        root.searchMapState = null
        mapView.clearSearchResults()
        mapView.restoreBrowseCamera(saved.center, saved.zoom)
        if (saved.wasFollowing && !root.planningActive)
            mapView.setFollowMe(true, false)
        if (restore) saved.restore()
        else if (place) saved.commit(place)
    }

    function chooseJourneyPlace(field, active) {
        SearchController.query = ""
        var label = field === "from" ? qsTr("Select starting point") :
                    field === "via" ? qsTr("Select via point") : qsTr("Select destination")
        var chosen = function(place) {
            if (active) {
                if (!mapView.hasFreshFix() || mapView.gpsStale ||
                    !(field === "via" ? Navigator.appendDrivingStop(place) : Navigator.changeDrivingDestination(place)))
                    snackbar.show(qsTr("A reliable GPS fix and passenger confirmation when moving are required to change your journey."), "", 4000)
                else AppSettings.addRecent(place)
            } else { root.applyPlannerPlace(field, place); root.showPlanner() }
        }
        var allowCharging = field !== "from" && (active || TripPlanner.selectedMode === "car")
        root.openNativeSearch({"showSavedPlaces": true, "allowMapSelection": true, "allowCharging": allowCharging}, chosen,
            allowCharging ? function(commit) {
                root.openChargingSearch(commit, active, active ? Navigator.destination : TripPlanner.to, field)
            } : null, label, active ? root.journeyManagerPage : null)
    }

    function openSearch(planDirectly) {
        if (planDirectly === true) SearchController.query = ""
        var chosen = function(place) {
            AppSettings.addRecent(place)
            if (planDirectly === true) root.startPlanning(place)
            else root.openPlaceCard(place)
        }
        root.openNativeSearch({"showSavedPlaces": planDirectly === true, "allowMapSelection": planDirectly === true, "allowCharging": true},
            chosen, function(commit) { root.openChargingSearch(commit, false, null) },
            planDirectly === true ? qsTr("Select destination") : "")
    }

    function showChargingDetails(station) {
        if (!station || !station.ocmId) return
        if (!root.nativePageStack) return
        root.nativePageStack.push(Qt.resolvedUrl("screens/ChargingStationPage.qml"), {"station": station})
    }


    function openRailwaySearch() {
        if (!root.nativePageStack) return

        RailwayJourney.clearSearch()

        var page = root.nativePageStack.push(
            Qt.resolvedUrl("screens/RailwaySearchScreen.qml"))

        if (!page) return

        page.trainChosen.connect(function(trainId, operatingDate) {
            root.openRailwayJourney(trainId, operatingDate)
        })
    }

    function openRailwayJourney(trainId, operatingDate) {
        if (!root.nativePageStack) return

        var page = root.nativePageStack.push(
            Qt.resolvedUrl("screens/RailwayJourneyScreen.qml"))

        if (!page) return

        RailwayJourney.openJourney(trainId, operatingDate)
    }

    function openTransitSearch(savedState) {
        if (!root.nativePageStack) return null
        var page=root.nativePageStack.push(Qt.resolvedUrl("screens/TransitStopSearch.qml"), savedState || {})
        if (!page) return null
        page.gpsAvailable=Qt.binding(function() { return mapView.hasFix && mapView.fixAccuracy>=0 && mapView.fixAccuracy<=mapView.maxFixAccuracy })
        page.gpsLat=Qt.binding(function() { return mapView.myLat })
        page.gpsLng=Qt.binding(function() { return mapView.myLng })
        page.stopChosen.connect(function(stop) { root.openTransitBoard(stop, false, page) })
        return page
    }

    function planFromTransitStop(stop, field) {
        if (root.navItem || root.mapSelectionCallback || !stop ||
                typeof stop.lat !== "number" || typeof stop.lng !== "number" ||
                !isFinite(stop.lat) || !isFinite(stop.lng) ||
                Math.abs(stop.lat)>90 || Math.abs(stop.lng)>180) return
        var place={}
        for (var key in stop) place[key]=stop[key]
        place.title=stop.name || stop.title || ""
        place.navLat=stop.lat
        place.navLng=stop.lng
        place.provider="transitous"
        place.category="transitStop"
        var wasPreview = root.serviceMapPreview
        root.closeServiceMapPreview(false)
        root.returnToMapPage()
        if (wasPreview) {
            TransitBoard.closeService()
            TransitBoard.closeBoard()
        }
        TransitBoard.clearNearby()
        if (root.planningActive) {
            TransitBoard.closeBoard()
            stack.clear()
            root.applyPlannerPlace(field,place)
            root.showPlanner()
        } else {
            TripPlanner.selectedMode="transit"
            if (field==="from") root.openSearchFrom(place)
            else root.startPlanning(place)
        }
    }

    function openTransitBoard(stop, arrivals, searchPage) {
        if (!root.nativePageStack) return
        TransitBoard.openBoard(stop, arrivals)
        if (!root.pushTransitBoard(searchPage || null)) TransitBoard.closeBoard()
    }
    function pushTransitBoard(searchPage) {
        var page=root.nativePageStack.push(Qt.resolvedUrl("screens/TransitBoardScreen.qml"))
        if (!page) return null
        page.serviceChosen.connect(function(service) { root.openTransitService(service, page, searchPage) })
        page.journeyRequested.connect(root.planFromTransitStop)
        return page
    }

    property bool serviceMapPreview: false
    property var serviceMapStop: null
    property var servicePreviewReturn: null
    property bool servicePreviewWasFollowing: false
    function closeServiceMapPreview(restorePages) {
        var restore = root.servicePreviewReturn
        var wasPreview = root.serviceMapPreview
        root.servicePreviewReturn=null
        mapView.clearServiceRoute()
        root.serviceMapStop=null
        root.serviceMapPreview=false
        if (wasPreview && root.servicePreviewWasFollowing && !root.planningActive && !root.navItem)
            mapView.setFollowMe(true, false)
        root.servicePreviewWasFollowing=false
        if (restorePages && restore) restore()
    }
    function openTransitService(service, boardPage, searchPage) {
        if (!service) return

        var validDarwin = service.provider === "darwin" &&
                          !!service.darwinServiceId

        if (!service.tripId && !validDarwin) return
        TransitBoard.openService(service)
        if (!root.pushTransitService(boardPage, searchPage, {})) TransitBoard.closeService()
    }
    function pushTransitService(boardPage, searchPage, savedState) {
        var page=root.nativePageStack.push(Qt.resolvedUrl("screens/TransitServiceScreen.qml"), savedState || {})
        if (!page) return null
        page.journeyRequested.connect(root.planFromTransitStop)
        page.railwayTrackingRequested.connect(function(trainId, operatingDate) {
            if (root.nativePageStack.currentPage === page)
                root.openRailwayJourney(trainId, operatingDate)
        })
        page.mapRequested.connect(function(segments,stops,selectedId) {
            if (root.navItem || root.mapSelectionCallback || root.nativePageStack.currentPage !== page) return
            if (!mapView.showServiceRoute(segments,stops,selectedId)) return
            var searchState = searchPage ? {"tab":searchPage.tab,"submitted":searchPage.submitted,
                "searchText":searchPage.searchText,"nearbyRequested":searchPage.nearbyRequested} : null
            var serviceState = {"showTravelInfo":page.showTravelInfo,"savedScroll":page.scrollPosition}
            if (searchPage) searchPage.preserveNearby=true
            boardPage.preserveForMap=true
            page.preserveForMap=true
            TransitBoard.setBoardForeground(false)
            root.servicePreviewReturn=function() {
                var restoredSearch=searchState ? root.openTransitSearch(searchState) : null
                var restoredBoard=root.pushTransitBoard(restoredSearch)
                if (restoredBoard) {
                    if (!root.pushTransitService(restoredBoard,restoredSearch,serviceState)) TransitBoard.closeService()
                } else {
                    TransitBoard.closeService()
                    TransitBoard.closeBoard()
                }
            }
            root.servicePreviewWasFollowing=mapView.followMe
            mapView.setFollowMe(false,false)
            root.serviceMapPreview=true
            root.returnToMapPage()
        })
        return page
    }

    property var placePage: null
    property var placePreviewState: null
    readonly property bool placeMapPreview: placePreviewState !== null

    property int mapPoiRequestId: 0
    property var mapPoiCamera: null
    property real mapPoiZoom: 0
    property real mapPoiCameraTolerance: 2
    readonly property bool canBrowseMapPois: mapView.localMap && mapView.localMapState === "ready"
        && AppSettings.mapLabels !== "minimal" && !root.navItem && !mapView.freeDriving
        && !root.mapSelectionCallback && !root.serviceMapPreview && !root.routeMapPreview
        && !root.placeMapPreview && !root.searchMapPreview && !root.planningActive && !root.placePage
        && stack.depth === 0 && root.nativePageStack
        && root.nativePageStack.currentPage === root.parent && Qt.application.active
    onCanBrowseMapPoisChanged: if (!canBrowseMapPois) {
        ++root.mapPoiRequestId
        SearchController.cancelMapPois()
    }
    function inspectMapPoi(coordinate, zoom, metresPerPixel) {
        if (!root.canBrowseMapPois || !coordinate || !coordinate.isValid) return
        root.mapPoiCamera = mapView.selectionCenter()
        root.mapPoiZoom = zoom
        root.mapPoiCameraTolerance = isFinite(metresPerPixel) && metresPerPixel > 0
            ? Math.max(1, Math.min(20, 8 * metresPerPixel)) : 2
        SearchController.requestMapPois(coordinate.latitude, coordinate.longitude,
                                        zoom, metresPerPixel, ++root.mapPoiRequestId)
    }
    function showMapPoiCandidates(places, requestId) {
        if (requestId !== root.mapPoiRequestId || !root.canBrowseMapPois || !places.length) return
        var center = mapView.selectionCenter()
        if (!center || !center.isValid || !root.mapPoiCamera || !root.mapPoiCamera.isValid
            || center.distanceTo(root.mapPoiCamera) > root.mapPoiCameraTolerance
            || Math.abs(mapView.mapZoomLevel - root.mapPoiZoom) > 0.1) return
        if (places.length === 1) {
            root.openNativePlace(places[0], true, "place")
            return
        }
        var page = root.nativePageStack.push(Qt.resolvedUrl("screens/MapPoiChoices.qml"), {"places": places})
        if (page) page.placeChosen.connect(function(place) {
            if (root.nativePageStack.currentPage !== page) return
            // Pop back to the map before showing the selected place.
            root.returnToMapPage()
            root.openNativePlace(place, true, "place")
        })
    }

    function openTransitMarker(stop) {
        if (!stop || !stop.stopId || root.mapSelectionCallback || root.navItem || root.placeMapPreview) return
        var place={}
        for (var key in stop) place[key]=stop[key]
        place.title=stop.name || stop.title || ""
        root.openNativePlace(place,true,"place")
    }
    function openChargingMarker(station) {
        if (root.mapSelectionCallback || root.placeMapPreview) return
        if (root.navItem) {
            if (Navigator.mode === "car" && stack.depth === 1)
                root.openJourneyManager(station)
            return
        }
        root.openNativePlace(station,true,"place")
    }
    function openMapPoint(lat,lng) {
        if (root.placeMapPreview) return
        var place={"title":qsTr("Dropped pin"),"address":"","lat":lat,"lng":lng,"navLat":lat,"navLng":lng}
        if (root.navItem) { root.openJourneyManager(place); return }
        var page=root.openNativePlace(place,true,"place")
        if (page) root.lookupMapLabel(place,function(p){if(root.placePage===page) page.place=p})
    }
    function openSearchFrom(fromPlace) {
        SearchController.query = ""
        root.openNativeSearch({"showSavedPlaces": true, "allowMapSelection": true},
            function(place) { root.startPlanning(place, fromPlace) }, null, qsTr("Select destination"))
    }

    function openPlaceCard(place,kind) { root.openNativePlace(place,false,kind || "destination") }

    function openNativePlace(place,actions,kind) {
        if (!root.nativePageStack || root.placePage) return null
        var planning=root.planningActive
        var page=root.nativePageStack.push(Qt.resolvedUrl("screens/PlaceCard.qml"),{
            "place":place,"journeyActions":actions,"planningJourney":planning,
            "viaAvailable":planning && TripPlanner.selectedMode==="car" && TripPlanner.vias.length<5
        })
        if (!page) return null
        root.placePage=page
        if (place.mapPoi && place.mapPoiName) SearchController.requestMapPoiDetails(place)
        page.dismissed.connect(function(){
            if(root.placePage===page) {
                root.placePage=null
                mapView.removePin("placepreview")
            }
        })
        page.chargingDetailsRequested.connect(root.showChargingDetails)
        page.transitBoardRequested.connect(function(stop,arrivals){root.openTransitBoard(stop,arrivals,null)})
        function choose(field,p) {
            root.placePage=null
            root.returnToMapPage()
            mapView.removePin("placepreview")
            root.closeRouteMapPreview()
            if (planning && root.planningActive) {
                root.applyPlannerPlace(field,p)
                root.showPlanner()
            } else if (field==="from") root.openSearchFrom(p)
            else root.startPlanning(p)
        }
        page.directionsClicked.connect(function(p){choose("to",p)})
        page.journeyPointChosen.connect(choose)
        page.mapRequested.connect(function(){
            if(root.nativePageStack.currentPage!==page) return
            root.placePreviewState={"place":page.place,"actions":actions,"kind":kind}
            page.preserveForMap=true
            root.placePage=null
            root.returnToMapPage()
            mapView.setFollowMe(false,false)
            mapView.showPin("placepreview",root.placePreviewState.place,kind)
            mapView.fitCoordinates([root.placeCoord(root.placePreviewState.place)],false)
        })
        return page
    }

    function closePlacePreview() {
        var saved=root.placePreviewState
        if(!saved) return
        root.placePreviewState=null
        mapView.removePin("placepreview")
        if(root.planningActive) root.showPlanner()
        root.openNativePlace(saved.place,saved.actions,saved.kind)
    }

    function placeCoord(p) {
        var lat = p.navLat !== undefined ? p.navLat : p.lat
        var lng = p.navLng !== undefined ? p.navLng : p.lng
        return QtPositioning.coordinate(lat, lng)
    }

    property var plannerPage: null
    property real plannerScroll: 0
    function abandonPlanning() {
        root.planningActive=false
        root.plannerPage=null
        root.planningDetails=null
        root.closeRouteMapPreview()
        TripPlanner.clear()
        mapView.clearRoutes()
        mapView.clearPins()
        if (!root.navItem) mapView.setFollowMe(true,false)
    }
    function startPlanning(toPlace, fromPlace) {
        root.returnToMapPage()
        root.planningActive = true
        root.planningDetails = null
        root.plannerScroll = 0
        TripPlanner.clearVias()
        TripPlanner.from = fromPlace || root.meAsPlace()
        TripPlanner.to = toPlace
        TripPlanner.plan()
        stack.clear()
        mapView.setFollowMe(false,false)
        root.showPlanner()
    }
    function showPlanner() {
        if (!root.planningActive || !root.nativePageStack) return
        if (root.plannerPage) return
        var item = root.nativePageStack.push(Qt.resolvedUrl("screens/PlannerScreen.qml"), {"savedScroll":root.plannerScroll})
        if (!item) { root.abandonPlanning(); return }
        root.plannerPage=item
        item.dismissed.connect(function() { if (root.plannerPage === item) root.abandonPlanning() })
        item.openDetails.connect(function(){root.openDetails()})
        item.mapRequested.connect(function(){root.openRouteMapPreview()})
        item.routePoisRequested.connect(function(){
            var route=TripPlanner.selected
            if (!root.planningActive || route.provider !== "valhalla" ||
                    !route.coordinates || route.coordinates.length < 2) return
            var page=root.nativePageStack.push(Qt.resolvedUrl("screens/RoutePoiScreen.qml"),
                                               {"routeCoordinates":route.coordinates})
            if (page) page.placeChosen.connect(function(place){
                if(root.nativePageStack.currentPage===page && !page.routeChanged)
                    root.openNativePlace(place,true,"via")
            })
        })
        item.editField.connect(function(field){root.chooseJourneyPlace(field,false)})
        item.transitTimeRequested.connect(function(){
            var page=root.nativePageStack.push(Qt.resolvedUrl("screens/TransitTimeScreen.qml"))
            if (page) page.closed.connect(function(){if(root.nativePageStack.currentPage===page) root.nativePageStack.pop()})
        })
        item.transitPreferencesRequested.connect(function(){
            var page=root.nativePageStack.push(Qt.resolvedUrl("screens/TransitPreferencesScreen.qml"))
            if (page) page.closed.connect(function(){if(root.nativePageStack.currentPage===page) root.nativePageStack.pop()})
        })
    }

    function openDetails(savedState) {
        if (!root.nativePageStack || !root.planningActive) return
        root.showPlanner()
        var mode = TripPlanner.selectedMode
        var url = mode === "transit" ? Qt.resolvedUrl("screens/TransitDetailsScreen.qml") : Qt.resolvedUrl("screens/RouteDetailsScreen.qml")
        var item = root.nativePageStack.push(url, savedState || {})
        if (item) {
            root.planningDetails = item
            item.closed.connect(function() {
                if (root.nativePageStack.currentPage === item) root.nativePageStack.pop()
                root.planningDetails = null
            })
            item.previewRequested.connect(root.openRouteMapPreview)
            item.startNavigation.connect(function() { root.startNavigation(false) })
        }
    }

    property var navItem: null
    property int navTilt: 0
    // The itinerary currently being followed (replaced when a reroute or a
    // newly added stop produces a new one).
    property var navItinerary: null
    property var stopCandidate: null
    property bool stopLookup: false
    property int stopPinCount: 0
    // Distance of the driving camera, chosen with the slider; lasts for the
    // app session. 18.3 is the default street-level view.
    property real povZoom: 18.3

    // simulate: true plays back the planned route's own coordinates as fake
    // GPS instead of waiting for a real fix — used by the `navigate` dev
    // screen and (once wired to a Settings toggle, Milestone 2 step 6) by
    // testers without driving anywhere.
    function startNavigation(simulate) {
        if (!simulate && AppTools.devScreen === "" && !AppTools.fixtures) {
            if (root.provisional(TripPlanner.from) || root.provisional(TripPlanner.to)) {
                snackbar.show(qsTr("Waiting for GPS before starting navigation."), "", 4000)
                return
            }
            if (!mapView.hasFreshFix()) {
                snackbar.show(qsTr("Waiting for a reliable GPS fix."), "", 4000)
                return
            }
        }
        var itin = TripPlanner.selected
        if (itin && itin.previewOnly) {
            snackbar.show(qsTr("This journey has incomplete navigation information and is available for preview only."), "", 4000)
            return
        }
        // Same emptiness check as updateRoutePreview() below: a QVariantMap
        // exposed to QML doesn't reliably support Object.keys(), so check a
        // concrete field instead of the map's own "shape".
        if (!itin || !itin.coordinates || itin.coordinates.length < 2) {
            // Not planned yet (e.g. a dev screen that just called
            // startPlanning()): wait for that fixture/network response.
            if (AppTools.devScreen === "" && !AppTools.fixtures) {
                snackbar.show(qsTr("Wait for route calculation to finish."), "", 4000)
                return
            }
            var conn = function() {
                TripPlanner.resultsChanged.disconnect(conn)
                root.startNavigation(simulate)
            }
            TripPlanner.resultsChanged.connect(conn)
            return
        }
        root.closeRouteMapPreview()
        root.returnToMapPage()
        root.planningActive = false
        root.planningDetails = null
        root.navItinerary = itin
        // Free drive ends here; the 3D style stays when the route is a car one.
        root._resumeFollow = false
        mapView.setFollowMe(false, itin.mode === "car" && AppSettings.view3d)
        Navigator.start(itin, TripPlanner.to)
        if (itin.mode === "car") {
            RoadAlerts.setRoute(itin.coordinates)
            RoadAlerts.setRouteLimits(itin.speedLimits || [])
        } else
            RoadAlerts.clearRoute()
        if (itin.mode === "transit" && simulate)
            Navigator.setSimulationClock(true, 6.0)
        // Car gets a pitched, heading-up 3D view; walk/bike/transit stay
        // flat and north-up.
        root.navTilt = itin.mode === "car" && AppSettings.view3d ? 60 : 0
        root._lastOverlayFraction = -1
        root._overlayCum = []
        mapView.startFollowMode(root.navTilt, simulate)
        stack.clear()
        var item = stack.push(Qt.resolvedUrl("screens/NavigationScreen.qml"),
                              {"simulate": simulate === true, "povControls": false, "povZoom": root.povZoom})
        root.navItem = item
        if (item) {
            item.gpsAccuracy = Qt.binding(function() { return mapView.fixAccuracy })
            item.gpsStale = Qt.binding(function() { return mapView.gpsStale })
            item.currentRoadText = Qt.binding(function() {
                return root.roadLookupActive && mapView.hasFreshFix() && !mapView.gpsStale
                       && mapView.fixAccuracy >= 0 && mapView.fixAccuracy <= 35
                       ? (root.routeCurrentRoad || SearchController.currentRoad) : ""
            })
            item.closed.connect(function() { root.stopNavigation() })
            item.positionSimulated.connect(function(lat, lng, heading) {
                mapView.setFollowTarget(lat, lng, heading, -1)
                RoadAlerts.updatePosition(lat, lng, -1, heading)
            })
            item.povZoomChanged.connect(function() {
                root.povZoom = item.povZoom
                mapView.setPovZoom(item.povZoom)
            })
            item.manageJourneyRequested.connect(function() { root.openJourneyManager() })
            item.addStopRequested.connect(function() {
                if (root.stopCandidate)
                    Navigator.addStop(root.stopCandidate)
                root.clearStopCandidate()
            })
            item.stopCandidateDismissed.connect(function() { root.clearStopCandidate() })
            item.followToggled.connect(function(want) {
                mapView.setFollowActive(want, root.navTilt)
            })
        }
    }

    property var journeyManagerPage: null
    function openJourneyManager(selectedPlace) {
        if (!root.nativePageStack || root.journeyManagerPage) return
        Navigator.clearJourneyPassenger()
        if (!Navigator.journeyEditAvailable || mapView.gpsStale || !mapView.hasFreshFix()) {
            snackbar.show(qsTr("A reliable GPS fix and passenger confirmation when moving are required to change your journey."), "", 4000)
            return
        }
        var item=root.nativePageStack.push(Qt.resolvedUrl("screens/JourneyManager.qml"),{
            "gpsReady":Qt.binding(function(){return mapView.hasFreshFix() && !mapView.gpsStale}),
            "selectedPlace":selectedPlace || null
        })
        if(!item) return
        root.journeyManagerPage=item
        item.dismissed.connect(function(){ if (root.journeyManagerPage === item) root.journeyManagerPage = null })
        item.closed.connect(function(){
            if(root.nativePageStack.currentPage===item) root.nativePageStack.pop()
        })
        item.choosePlace.connect(function(field){root.chooseJourneyPlace(field,true)})
        if(selectedPlace && !selectedPlace.ocmId)
            root.lookupMapLabel(selectedPlace,function(p){if(root.journeyManagerPage===item && item.selectedPlace) item.selectedPlace=p})
    }

    // Tapping (or long-pressing) the map while walking or cycling offers to
    // add that spot as a stop. Returns true when the tap was used for that.
    function mapTappedDuringNav(coordinate) {
        if (!root.navItem || Navigator.state !== "guiding"
                || (Navigator.mode !== "pedestrian" && Navigator.mode !== "bicycle"))
            return false
        var lat = coordinate.latitude, lng = coordinate.longitude
        root.stopCandidate = {
            "title": qsTr("Dropped pin"), "address": "",
            "lat": lat, "lng": lng, "navLat": lat, "navLng": lng
        }
        mapView.removePin("stopcand")
        mapView.showPin("stopcand", root.stopCandidate, "place")
        root.navItem.stopCandidate = root.stopCandidate
        root.stopLookup = true
        SearchController.reverse(lat, lng)
        return true
    }

    function clearStopCandidate() {
        root.stopCandidate = null
        root.stopLookup = false
        mapView.removePin("stopcand")
        if (root.navItem)
            root.navItem.stopCandidate = null
    }

    function redrawStopPins() {
        for (var i = 0; i < root.stopPinCount; i++)
            mapView.removePin("stop" + i)
        var stops = Navigator.stops
        for (var j = 0; j < stops.length; j++)
            mapView.showPin("stop" + j, stops[j], "place")
        root.stopPinCount = stops.length
    }

    Connections {
        target: Navigator
        onStopsChanged: if (root.navItem) root.redrawStopPins()
        onRerouted: {
            if (!root.navItem)
                return
            root.navItinerary = newItinerary
            if (Navigator.mode === "car") {
                RoadAlerts.setRoute(newItinerary.coordinates)
                RoadAlerts.setRouteLimits(newItinerary.speedLimits || [])
            }
            mapView.clearRoutes()
            mapView.showRoutes([newItinerary], 0)
            root._lastOverlayFraction = -1
            root._overlayCum = []
        }
    }

    function stopNavigation() {
        if (root.journeyManagerPage) {
            root.journeyManagerPage=null
            Navigator.clearJourneyPassenger()
            root.returnToMapPage()
        }
        var completedCar = Navigator.state === "arrived" && Navigator.mode === "car"
        root.clearStopCandidate()
        for (var i = 0; i < root.stopPinCount; i++)
            mapView.removePin("stop" + i)
        root.stopPinCount = 0
        root.navItinerary = null
        root.mapSelectionCallback = null
        root.mapSelectionCancelled = null
        root.mapLabelCallback = null
        mapLabelTimeout.stop()
        Navigator.stop()
        Navigator.setSimulationClock(false)
        RoadAlerts.clearRoute()
        mapView.stopFollowMode()
        mapView.clearRoutes()
        mapView.clearPins()
        stack.clear()
        root.navItem = null
        // A completed car journey enters free drive immediately.
        mapView.setFollowMe(true, false)
        if (completedCar) mapView.enterFreeDriveAfterArrival()
    }

    Connections {
        target: mapView
        onFollowInterrupted: if (root.navItem) root.navItem.following = false
        onFollowResumed: if (root.navItem) root.navItem.following = true
    }

    // Greys out the part of the selected route already covered, up to the
    // distance Navigator has matched (points aren't evenly spaced, so this
    // has to go by metres, not by point count). Throttled to ~20m of travel.
    property real _lastOverlayFraction: -1
    property var _overlayCum: []
    function updateTraveledOverlay() {
        if (!root.navItem || Navigator.mode === "transit")
            return
        var frac = Navigator.traveledFraction
        var itin = root.navItinerary || TripPlanner.selected
        var coords = itin.coordinates || []
        if (coords.length < 2)
            return
        var totalLen = itin.length || 0
        var minStep = totalLen > 0 ? 20 / totalLen : 0.02
        if (frac < root._lastOverlayFraction + minStep && frac < 0.999)
            return
        root._lastOverlayFraction = frac
        var cum = root._overlayCum
        if (cum.length !== coords.length) {
            cum = [0]
            for (var i = 1; i < coords.length; i++)
                cum.push(cum[i - 1] + coords[i - 1].distanceTo(coords[i]))
            root._overlayCum = cum
        }
        var done = frac * cum[cum.length - 1]
        var n = 1
        while (n < cum.length - 1 && cum[n] < done)
            n++
        var line = coords.slice(0, n)
        var a = coords[n - 1], b = coords[n]
        var t = cum[n] > cum[n - 1] ? Math.min(1, (done - cum[n - 1]) / (cum[n] - cum[n - 1])) : 1
        line.push(QtPositioning.coordinate(a.latitude + (b.latitude - a.latitude) * t,
                                           a.longitude + (b.longitude - a.longitude) * t))
        mapView.setTraveledCoordinates(line)
    }

    Connections {
        target: Navigator
        onManeuverChanged: root.updateTraveledOverlay()
    }

    function openMenu() {
        if (!root.nativePageStack) return
        var item = root.nativePageStack.push(Qt.resolvedUrl("screens/HomeSheet.qml"))
        if (item) {
            item.railwayTapped.connect(function() {
                root.openRailwaySearch()
            })
        }

        if (item) {
            // Search and place cards still belong to the shared map stack.
            // Return to that stack before opening them; Settings stays native.
            item.searchTapped.connect(function() {
                if (root.nativePageStack.currentPage !== item) return
                root.openSearch(false)
            })
            item.placeTapped.connect(function(place) {
                if (root.nativePageStack.currentPage !== item) return
                root.nativePageStack.pop()
                root.openPlaceCard(place)
            })
            item.settingsTapped.connect(function() { root.openSettings() })
        }
    }

    function openLayers() {
        if (root.nativePageStack)
            root.nativePageStack.push(Qt.resolvedUrl("screens/LayersSheet.qml"))
    }

    function openSettings() {
        if (!root.nativePageStack) return
        var item = root.nativePageStack.push(Qt.resolvedUrl("screens/SettingsScreen.qml"))
        if (item) {
            item.aboutRequested.connect(function() { root.openAbout() })
            item.signDataRequested.connect(function() { root.openSignPacks() })
            item.offlineMapsRequested.connect(function() {
                if (!root.navItem && !mapView.freeDriving)
                    root.nativePageStack.push(Qt.resolvedUrl("screens/OfflineMapsScreen.qml"))
            })
        }
    }

    function openSignPacks() {
        if (root.nativePageStack)
            root.nativePageStack.push(Qt.resolvedUrl("screens/SignPacksScreen.qml"),
                                      {"nativePageStack": root.nativePageStack})
    }

    function openAbout() {
        if (root.nativePageStack)
            root.nativePageStack.push(Qt.resolvedUrl("screens/AboutScreen.qml"))
    }

    readonly property bool roadLookupActive: AppSettings.currentRoadPanel
        && Qt.application.state === Qt.ApplicationActive
        && (mapView.freeDriving || (root.navItem !== null && Navigator.mode === "car"
             && Navigator.state !== "arrived" && Navigator.state !== "error"))
        && !mapView.simulating
    readonly property string routeCurrentRoad: {
        if (!root.navItem || Navigator.mode !== "car" || Navigator.state !== "guiding"
                || !Navigator.snapped || Navigator.offRoute || Navigator.rerouting)
            return ""
        var g = Navigator.junctionGuidance || {}
        var name = g.currentRoadName || ""
        var ref = g.currentRoadRef || ""
        return ref && name && ref !== name ? ref + " · " + name : ref || name
    }
    onRoadLookupActiveChanged: {
        if (!roadLookupActive) SearchController.clearCurrentRoad()
    }
    Timer {
        interval: 1000
        repeat: true
        running: root.roadLookupActive
        onTriggered: {
            if (!mapView.hasFreshFix() || mapView.gpsStale || mapView.fixAccuracy < 0 || mapView.fixAccuracy > 35
                    || root.routeCurrentRoad !== "") {
                SearchController.clearCurrentRoad()
                return
            }
            SearchController.updateCurrentRoad(mapView.myLat, mapView.myLng)
        }
    }

    MapView {
        id: mapView
        anchors.fill: parent
        freeDriveAllowed: stack.depth === 0 && !root.navItem && !root.serviceMapPreview && !root.planningActive && !root.placeMapPreview && !root.searchMapPreview
        chargingMapAllowed: !root.mapSelectionCallback && !root.serviceMapPreview && (stack.depth === 0 || (stack.depth === 1 && (root.planningActive || !!root.navItem))) && !root.placeMapPreview && !root.searchMapPreview
        transitLayerEnabled: AppSettings.transitStopLayer
        transitMapAllowed: !root.mapSelectionCallback && !root.serviceMapPreview && !root.navItem && (stack.depth === 0 || (stack.depth === 1 && root.planningActive)) && !root.placeMapPreview && !root.searchMapPreview
        onServiceStopClicked: if (root.serviceMapPreview) root.serviceMapStop=stop
        onTransitStopClicked: if (!root.searchMapPreview) root.openTransitMarker(stop)
        onChargingStationClicked: if (!root.searchMapPreview) root.openChargingMarker(station)
        onSearchResultClicked: root.selectSearchMapMarker(index)
        onUsableFixReceived: root.refreshPlanningLocation()
        onMapClicked: if (!root.mapSelectionCallback && !root.searchMapPreview) root.mapTappedDuringNav(coordinate)
        onMapPoiTapped: root.inspectMapPoi(coordinate, zoom, metresPerPixel)
        onMapLongPressed: {
            ++root.mapPoiRequestId
            SearchController.cancelMapPois()
            if (root.mapSelectionCallback || root.serviceMapPreview || root.routeMapPreview || root.placeMapPreview || root.searchMapPreview) return
            if (root.mapTappedDuringNav(coordinate))
                return
            if (root.navItem && Navigator.mode !== "car") return
            if (root.navItem && stack.depth !== 1) return
            if (!root.navItem && stack.depth > (root.planningActive ? 1 : 0)) return
            var c = coordinate
            root.openMapPoint(c.latitude, c.longitude)
        }
    }

    Connections {
        target: SearchController
        onMapPoisFinished: root.showMapPoiCandidates(places, requestId)
        onMapPoiDetailsFinished: {
            if (!root.placePage || !root.placePage.place || root.placePage.place.id !== placeId) return
            var updated = {}
            for (var key in root.placePage.place) updated[key] = root.placePage.place[key]
            for (var field in details) if (details[field]) updated[field] = details[field]
            root.placePage.place = updated
        }
        onReverseFinished: {
            if (root.stopLookup) {
                root.stopLookup = false
                if (error.length === 0 && root.stopCandidate && root.navItem) {
                    var c = root.stopCandidate
                    c.title = place.title || c.title
                    c.address = place.address || ""
                    root.stopCandidate = c
                    root.navItem.stopCandidate = c
                }
                return
            }
            if (error.length === 0)
                root.openPlaceCard(place)
        }
    }

    function updateRoutePreview() {
        if (!root.planningActive || root.navItem) return
        var list = TripPlanner.results[TripPlanner.selectedMode] || []
        mapView.showRoutes(list, TripPlanner.selectedIndex)
        if (list.length > 0 && !root.searchMapPreview) {
            var it = list[TripPlanner.selectedIndex] || list[0]
            if (it.coordinates && it.coordinates.length > 0)
                mapView.fitCoordinates(it.coordinates, false)
        }
    }

    Connections {
        target: TripPlanner
        onResultsChanged: { if (root.routeMapPreview) root.closeRouteMapPreview(true); root.updateRoutePreview() }
        onSelectionChanged: {
            if (root.routeMapPreview && root.compareRoutesOnMap) {
                mapView.showRoutes(root.routePreviewAlternatives, TripPlanner.selectedIndex)
                return
            }
            if (root.routeMapPreview) root.closeRouteMapPreview(true)
            root.updateRoutePreview()
        }
    }

    // Layer requests are independent: do not imply that the base map or
    // another layer is busy. POI discovery will connect its own busy state.
    Row {
        id: mapLayerLoading
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.topMargin: M.topInset+M.spacingS
        anchors.leftMargin: root.mapLeftInset+M.spacingM
        spacing: 5*M.dp
        z: 21
        visible: !root.navItem && !root.mapSelectionCallback &&
                 !root.serviceMapPreview && !root.routeMapPreview && !root.searchMapPreview &&
                 (stack.depth===0 || (root.wide && root.planningActive))
        MapLayerSpinner {
            ringColor: "#168a51"
            loading: AppSettings.chargingLayer && mapView.chargingMapAllowed && ChargingMap.busy
        }
        MapLayerSpinner {
            ringColor: "#287cdb"
            loading: mapView.transitLayerEnabled && mapView.transitMapAllowed && TransitBoard.stopsBusy
        }
        MapLayerSpinner {
            ringColor: "#d58a19"
            loading: false // Reserved for the POI discovery layer in 1.3.
        }
    }

    MapControls {
        id: controls
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: M.spacingM
        anchors.rightMargin: M.spacingM
        z: 20
        visible: stack.depth === 0 && !root.navItem && !root.serviceMapPreview && !root.routeMapPreview && !root.searchMapPreview && !root.planningActive
        locating: mapView.followMe
        onLayersClicked: root.openLayers()
        onLocateClicked: mapView.locateMe()
    }

    Row {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: M.spacingL
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: M.spacingM
        z: 20
        visible: stack.depth === 0 && !mapView.freeDriving && !root.navItem && !root.serviceMapPreview && !root.routeMapPreview && !root.searchMapPreview && !root.planningActive

        RoundIconButton {
            width: 56 * M.dp; height: width
            iconName: "search"
            onClicked: root.openSearch(false)
        }
        RoundIconButton {
            width: 56 * M.dp; height: width
            iconName: "train"
            onClicked: root.openTransitSearch()
        }
        RoundIconButton {
            width: 56 * M.dp; height: width
            iconName: "menu"
            onClicked: root.openMenu()
        }
        RoundIconButton {
            width: 56 * M.dp; height: width
            iconName: "directions"
            bg: M.primary
            iconColor: M.primaryInk
            onClicked: root.openSearch(true)
        }
    }

    ScreenStack {
        id: stack
        visible: !root.mapSelectionCallback && !root.serviceMapPreview && !root.routeMapPreview && !root.searchMapPreview
        z: 30
        panelWidth: root.mapLeftInset
    }

    Card {
        visible: root.placeMapPreview
        z: 46
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: M.spacingM
        anchors.topMargin: M.topInset + M.spacingM
        height: 64*M.dp
        Silica.Button {
            anchors.centerIn: parent
            text: qsTr("Return to place details")
            onClicked: root.closePlacePreview()
        }
    }
    MapPreviewBanner {
        visible: root.searchMapPreview
        z: 46
        anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: M.spacingM
        anchors.topMargin: M.topInset + M.spacingM
        title: qsTr("Search results (%1)").arg(root.searchMapCount)
        onBackRequested: root.closeSearchResultsMap(true)
    }
    Card {
        visible: root.searchMapPreview
        z: 46
        anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: M.spacingM
        height: searchMapActions.height + 2*M.spacingS
        Column {
            id: searchMapActions
            x: M.spacingM; y: M.spacingS
            width: parent.width - 2*M.spacingM
            spacing: M.spacingS
            MText {
                width: parent.width
                variant: "subtitle"
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
                text: root.searchMapSelected ? root.searchMapSelected.title : qsTr("Tap a marker to see a place")
            }
            MText {
                width: parent.width
                visible: !!root.searchMapSelected && text.length > 0
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
                variant: "caption"
                text: root.searchMapSelected ? (root.searchMapSelected.address || "") : ""
            }
            MText {
                width: parent.width
                visible: !!root.searchMapState && root.searchMapGroup >= 0
                    && root.searchMapState.groups[root.searchMapGroup].places.length > 1
                variant: "caption"
                wrapMode: Text.WordWrap
                text: visible ? qsTr("Place %1 of %2 here · Tap the marker again").arg(root.searchMapItem+1)
                    .arg(root.searchMapState.groups[root.searchMapGroup].places.length) : ""
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width
                visible: !!root.searchMapSelected
                text: root.searchMapState && root.searchMapState.selecting ? qsTr("Select place") : qsTr("Place details")
                onClicked: root.closeSearchResultsMap(false, root.searchMapSelected)
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width
                text: qsTr("Return to results")
                onClicked: root.closeSearchResultsMap(true)
            }
        }
    }
    MapPreviewBanner {
        visible: root.routeMapPreview
        z: 35
        anchors.top:parent.top; anchors.left:parent.left; anchors.right:parent.right
        anchors.margins:M.spacingM
        anchors.topMargin:M.topInset+M.spacingM
        title: qsTr("Route preview")
        onBackRequested: { root.closeRouteMapPreview(true); root.updateRoutePreview() }
    }
    Card {
        visible:root.routeMapPreview
        z:35
        anchors.bottom:parent.bottom; anchors.left:parent.left; anchors.right:parent.right
        anchors.margins:M.spacingM
        height:(root.compareRoutesOnMap ? 145 : 72)*M.dp
        Row {
            visible: root.compareRoutesOnMap
            anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
            anchors.margins: M.spacingS
            height: 65*M.dp
            spacing: M.spacingS
            Silica.Button {
                width: 90*M.dp
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Previous")
                enabled: TripPlanner.selectedIndex > 0
                onClicked: TripPlanner.selectedIndex = TripPlanner.selectedIndex - 1
            }
            Silica.Label {
                width: parent.width - 180*M.dp - 2*parent.spacing
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeSmall
                text: qsTr("Route %1 of %2").arg(TripPlanner.selectedIndex+1).arg(root.routePreviewAlternatives.length)
                    + "\n" + Fmt.duration(TripPlanner.selected.duration || 0) + " · "
                    + Fmt.distance(TripPlanner.selected.length || 0, AppSettings.units)
            }
            Silica.Button {
                width: 90*M.dp
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Next")
                enabled: TripPlanner.selectedIndex + 1 < root.routePreviewAlternatives.length
                onClicked: TripPlanner.selectedIndex = TripPlanner.selectedIndex + 1
            }
        }
        PrimaryButton {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: M.spacingS
            text:TripPlanner.selected.previewOnly ? qsTr("Preview only") : root.provisional(TripPlanner.from) || root.provisional(TripPlanner.to) ? qsTr("Waiting for GPS") : qsTr("Start navigation")
            enabled:!TripPlanner.selected.previewOnly && !root.provisional(TripPlanner.from) && !root.provisional(TripPlanner.to)
            iconName:"navigation"
            onClicked:root.startNavigation(false)
        }
    }
    MapPreviewBanner {
        visible: root.serviceMapPreview
        z: 35
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: M.spacingM
        anchors.topMargin: M.topInset+M.spacingM
        title: qsTr("Service route")
        onBackRequested: root.closeServiceMapPreview(true)
    }
    Card {
        visible: root.serviceMapPreview && !!root.serviceMapStop
        z: 35
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: M.spacingM
        height: serviceStopInfo.height+2*M.spacingM
        Column {
            id: serviceStopInfo
            x: M.spacingM; y: M.spacingM
            width: parent.width-2*M.spacingM
            spacing: M.spacingS
            MText {
                width: parent.width; variant: "title"; wrapMode: Text.WordWrap
                text: root.serviceMapStop ? root.serviceMapStop.name : ""
            }
            MText {
                width: parent.width; wrapMode: Text.WordWrap
                text: root.serviceMapStop ? qsTr("Arrival %1 · Departure %2").arg(root.serviceMapStop.arrivalText || "—").arg(root.serviceMapStop.departureText || "—") : ""
            }
            MText {
                width: parent.width; wrapMode: Text.WordWrap; variant: "caption"
                visible: !!root.serviceMapStop && !!root.serviceMapStop.platform
                text: qsTr("Platform %1").arg(root.serviceMapStop ? root.serviceMapStop.platform : "")
            }
            MText {
                visible: !!root.serviceMapStop && !!root.serviceMapStop.cancelled
                text: qsTr("Cancelled stop")
            }
            Row {
                spacing:M.spacingS
                TextButton { text:qsTr("Travel to"); onClicked:root.planFromTransitStop(root.serviceMapStop,"to") }
                TextButton { text:qsTr("Travel from"); onClicked:root.planFromTransitStop(root.serviceMapStop,"from") }
                TextButton { text:qsTr("Close"); onClicked:root.serviceMapStop=null }
            }
        }
    }
    Snackbar {
        id: snackbar
        z: 40
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: M.spacingM
        anchors.leftMargin: root.mapLeftInset + M.spacingM
        anchors.bottomMargin: (stack.depth === 0 && !mapView.freeDriving ? 80 * M.dp : 0) + M.spacingM
    }

    // --- Free drive and road alerts ---------------------------------------
    // Warnings run along a car route, or ahead of the car in free drive.
    Item {
        anchors.fill: parent
        z: 45
        visible: !!root.mapSelectionCallback
        Rectangle {
            anchors.centerIn: parent
            width: 30 * M.dp; height: 2 * M.dp
            color: M.primary
        }
        Rectangle {
            anchors.centerIn: parent
            width: 2 * M.dp; height: 30 * M.dp
            color: M.primary
        }
        Card {
            anchors.top: parent.top
            anchors.topMargin: M.topInset + M.spacingS
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width - 2*M.spacingM, 360*M.dp)
            height: selectionHeading.height + 2*M.spacingM
            Column {
                id: selectionHeading
                x: M.spacingM; y: M.spacingM
                width: parent.width - 2*M.spacingM
                MText { width: parent.width; variant: "subtitle"; text: root.mapSelectionTitle }
                MText { width: parent.width; wrapMode: Text.WordWrap; color: M.inkMuted; text: qsTr("Move the map to position the crosshair.") }
            }
        }
        Card {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: M.spacingM
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width - 2*M.spacingM, 360*M.dp)
            height: 64*M.dp
            Row {
                anchors.centerIn: parent
                spacing: M.spacingS
                TextButton { text: qsTr("Cancel"); onClicked: root.finishMapSelection(false, true) }
                PrimaryButton { text: qsTr("Use this location"); onClicked: root.finishMapSelection(true) }
            }
        }
    }

    Binding {
        target: RoadAlerts
        property: "active"
        value: (root.navItem !== null && Navigator.mode === "car") || mapView.freeDriving
    }

    Haptics { id: alertHaptics }
    SoundEffect {
        id: overspeedDing
        source: Qt.resolvedUrl("../assets/overspeed.wav")
        volume: 0.45
    }
    Connections {
        target: RoadAlerts
        onOverspeedStarted: {
            if (AppSettings.overspeedSound && (!root.navItem || !root.navItem.muted))
                overspeedDing.play()
        }
    }

    NavSystem {
        active: mapView.freeDriving
        managesDisplay: true
        // Hold the display for the entire foreground road-navigation session,
        // independently of transient GPS and routing states.
        screenOn: Qt.application.state === Qt.ApplicationActive
                  && (mapView.freeDriving
                      || (root.navItem !== null
                          && (Navigator.mode !== "transit"
                              || Navigator.transitPhase !== "ride"
                              || Navigator.state === "arrived")))
    }

    RoadAlertChip {
        z: 25
        // Clear of the sheet's side tab on wide screens.
        x: root.mapLeftInset + M.spacingM + (root.wide ? 36 * M.dp : 0)
        y: M.spacingM
        visible: mapView.freeDriving && !mapView.gpsStale && stack.depth === 0 && RoadAlerts.kind !== ""
    }

    Rectangle {
        z: 25
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: M.spacingM
        width: Math.min(roadLabel.implicitWidth + 2 * M.spacingM, parent.width - 2 * (64 * M.dp + M.spacingM))
        height: roadLabel.implicitHeight + 2 * M.spacingS
        radius: M.radiusPill
        color: M.surface
        border.color: M.outline
        border.width: 1
        visible: root.roadLookupActive && mapView.freeDriving && !root.navItem
                 && stack.depth === 0 && mapView.hasFreshFix() && !mapView.gpsStale
                 && mapView.fixAccuracy >= 0 && mapView.fixAccuracy <= 35
                 && SearchController.currentRoad !== "" && width > 0
        MText {
            id: roadLabel
            anchors.centerIn: parent
            width: Math.max(0, parent.width - 2 * M.spacingM)
            horizontalAlignment: Text.AlignHCenter
            font.family: M.navigationFontFamily
            variant: "subtitle"
            text: SearchController.currentRoad
        }
    }

    Card {
        z: 24
        anchors.right: parent.right
        anchors.rightMargin: M.spacingM
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(parent.width * 0.45, 180 * M.dp)
        height: freeIncidentText.implicitHeight + 2 * M.spacingS
        visible: mapView.freeDriving && !root.navItem && stack.depth === 0
                 && !mapView.gpsStale && TrafficIncidents.freeDriveIncidents.length > 0
        MText {
            id: freeIncidentText
            anchors.centerIn: parent
            width: parent.width - 2 * M.spacingS
            wrapMode: Text.WordWrap
            variant: "caption"
            text: parent.visible ? qsTr("Possible incident ahead · %1").arg(Fmt.distance(TrafficIncidents.freeDriveIncidents[0].distance, AppSettings.units)) : ""
        }
    }

    // Speed limit of the road, lower left (navigation shows its own).
    SpeedLimitSign {
        z: 25
        x: root.mapLeftInset + M.spacingM + (root.wide ? 36 * M.dp : 0)
        y: root.height - height - M.spacingM
        visible: mapView.freeDriving && !mapView.gpsStale && stack.depth === 0 && RoadAlerts.speedLimit > 0
                 && AppSettings.speedLimitSign
    }

    Connections {
        target: RoadAlerts
        onAlertStarted: {
            // The navigation screen's mute button silences the voice as well.
            if (root.navItem && root.navItem.muted)
                return
            if (AppSettings.vibration)
                alertHaptics.vibrate()
        }
        onNoDataChanged: {
            if (RoadAlerts.noData && !root._noDataShown) {
                root._noDataShown = true
                snackbar.show(qsTr("No speed limit or camera pack for this area. Download a country in Settings."), "", 6000)
            }
        }
    }

    // Screens on top of the map (search, planner, settings...) pause follow-me;
    // closing them brings it back.
    Connections {
        target: stack
        onDepthChanged: {
            if (root.mapSelectionCallback) root.finishMapSelection(false)
            if (root.mapLabelCallback) {
                root.mapLabelCallback = null
                root.mapLabelPlace = null
                mapLabelTimeout.stop()
            }
            if (stack.depth > 0) {
                if (mapView.followMe)
                    root._resumeFollow = true
                mapView.setFollowMe(false, false)
            } else if (root._resumeFollow && !mapView.navigating) {
                root._resumeFollow = false
                mapView.setFollowMe(true, false)
            }
        }
    }

    property var termsPage: null
    Timer {
        id: termsTimer
        interval: 1
        onTriggered: {
            if (!AppSettings.termsAccepted && root.nativePageStack && !root.termsPage)
                root.termsPage = root.nativePageStack.push(Qt.resolvedUrl("screens/FirstRunTerms.qml"))
        }
    }
    Connections {
        target: AppSettings
        onTermsAcceptedChanged: {
            if (AppSettings.termsAccepted && root.termsPage) {
                root.termsPage = null
                root.returnToMapPage()
            }
        }
    }

    function devSamplePlace() {
        return {
            "title": "Brandenburg Gate",
            "address": "Brandenburg Gate, Pariser Platz, 10117 Berlin, Germany",
            "lat": 52.51628, "lng": 13.37770,
            "navLat": 52.51628, "navLng": 13.37770
        }
    }

    function applyDevScreen(name) {
        AppSettings.termsAccepted = true
        if (name === "terms") {
            AppSettings.termsAccepted = false
            termsTimer.restart()
        } else if (name === "search") {
            root.openSearch()
        } else if (name === "place") {
            root.openPlaceCard(root.devSamplePlace())
        } else if (name === "planner") {
            root.startPlanning(root.devSamplePlace())
        } else if (name === "plannerpreview") {
            TripPlanner.selectedMode = "car"
            root.startPlanning(root.devSamplePlace())
        } else if (name === "plannerbike") {
            TripPlanner.selectedMode = "bicycle"
            root.startPlanning(root.devSamplePlace())
        } else if (name === "routedetails") {
            TripPlanner.selectedMode = "car"
            root.startPlanning(root.devSamplePlace())
            root.openDetails()
        } else if (name === "transitdetails") {
            TripPlanner.selectedMode = "transit"
            root.startPlanning(root.devSamplePlace())
            root.openDetails()
        } else if (name === "journeybar" && AppTools.fixtures) {
            root.startPlanning(root.devSamplePlace())
            TripPlanner.selectedMode = "car"
            root.startNavigation(true)
        } else if (name === "navigate") {
            // Simulated car navigation over the sample fixture route, for
            // testing/screenshots without a real drive (--fixtures required
            // for the coordinates to be non-empty).
            root.startPlanning(root.devSamplePlace())
            TripPlanner.selectedMode = "car"
            root.startNavigation(true)
        } else if (name === "navigatereal") {
            // Navigation fed by the device's own (or the emulator's) GPS fixes.
            root.startPlanning(root.devSamplePlace())
            TripPlanner.selectedMode = "car"
            root.startNavigation(false)
        } else if (name === "freedrive") {
            // Free drive over the sample fixture route, without a destination:
            // simulated fixes along it, with the sign pack in fixtures/.
            AppSettings.speedCameras = true
            TripPlanner.from = root.meAsPlace()
            TripPlanner.to = root.devSamplePlace()
            TripPlanner.selectedMode = "car"
            var devConn = function() {
                var itin = TripPlanner.selected
                if (!itin || !itin.coordinates || itin.coordinates.length < 2)
                    return
                TripPlanner.resultsChanged.disconnect(devConn)
                root.startDevFreeDrive(itin.coordinates)
            }
            TripPlanner.resultsChanged.connect(devConn)
            TripPlanner.plan()
        } else if (name === "homeset") {
            // Home and Work saved with long addresses (use a blank config dir).
            AppSettings.home = {"title": "Karl-Liebknecht-Strasse 1, 10178 Berlin, Germany", "address": "", "lat": 52.52, "lng": 13.40}
            AppSettings.work = {"title": "Unter den Linden 77, 10117 Berlin, Germany", "address": "", "lat": 52.516, "lng": 13.38}
            AppSettings.addSavedPlace({"title": "Tempelhofer Feld, Berlin, Germany", "address": "", "lat": 52.47, "lng": 13.40})
            AppSettings.addSavedPlace({"title": "Cafe Einstein Stammhaus, Kurfuerstenstrasse 58", "address": "", "lat": 52.50, "lng": 13.36})
            AppSettings.addSavedPlace({"title": "Mauerpark, Berlin", "address": "", "lat": 52.54, "lng": 13.40})
            AppSettings.addSavedPlace({"title": "Treptower Park, Berlin", "address": "", "lat": 52.49, "lng": 13.46})
        } else if (name === "navwalkstop") {
            // Simulated walk with a tapped-map "add stop" candidate showing.
            TripPlanner.selectedMode = "pedestrian"
            root.startPlanning(root.devSamplePlace())
            root.startNavigation(true)
            devStopTap.start()
        } else if (name === "navtransit") {
            // Simulated transit navigation (walk -> wait -> ride -> alight
            // -> walk -> arrived) over the sample fixture trip.
            TripPlanner.selectedMode = "transit"
            root.startPlanning(root.devSamplePlace())
            root.startNavigation(true)
        } else if (name === "layers") {
            root.openLayers()
        } else if (name === "settings") {
            root.openSettings()
        } else if (name === "signdata") {
            root.openSignPacks()
        } else if (name === "about") {
            root.openAbout()
        } else if (name === "locate") {
            locateRetry.start()
        } else if (name === "osmtest") {
            mapView.debugSetStyle(AppTools.debugOsmStyleJson())
        }
    }

    // Points every 14 m along the polyline, for the "freedrive" dev screen.
    property var _devDrive: []
    property int _devDriveIndex: 0

    function startDevFreeDrive(coords) {
        var pts = []
        for (var i = 0; i < coords.length - 1; i++) {
            var a = coords[i], b = coords[i + 1]
            var len = a.distanceTo(b)
            var hd = a.azimuthTo(b)
            for (var d = 0; d < len; d += 14) {
                var c = a.atDistanceAndAzimuth(d, hd)
                pts.push({"lat": c.latitude, "lng": c.longitude, "heading": hd})
            }
        }
        root._devDrive = pts
        root._devDriveIndex = 0
        mapView.simulating = true
        mapView.setFollowMe(true, false)
        devFreeDrive.start()
    }

    Timer {
        id: devFreeDrive
        interval: 250
        repeat: true
        onTriggered: {
            if (root._devDriveIndex >= root._devDrive.length) {
                stop()
                return
            }
            var p = root._devDrive[root._devDriveIndex++]
            mapView.simulateFix(p.lat, p.lng, 56, p.heading)
        }
    }

    Timer {
        id: devStopTap
        interval: 2500
        onTriggered: {
            var coords = (root.navItinerary || {}).coordinates || []
            if (coords.length > 2)
                root.mapTappedDuringNav(coords[Math.floor(coords.length * 0.6)])
        }
    }

    Timer {
        id: locateRetry
        interval: 500
        repeat: true
        property int tries: 0
        onTriggered: {
            tries += 1
            if (mapView.hasFix) {
                mapView.centerOnMe()
                stop()
            } else if (tries > 20) {
                stop()
            }
        }
    }

    // Android back key: closes the top screen like its own close button.
    // Returns false at the root, where the key should leave the app.
    function goBack() {
        if (!AppSettings.termsAccepted) return true
        if (root.searchMapPreview) { root.closeSearchResultsMap(true); return true }
        if (root.placeMapPreview) { root.closePlacePreview(); return true }
        if (root.serviceMapPreview) { root.closeServiceMapPreview(true); return true }
        if (root.routeMapPreview) { root.closeRouteMapPreview(true); root.updateRoutePreview(); return true }
        if (stack.depth === 0)
            return false
        var top = stack._stack[stack._stack.length - 1]
        if (top && top.closed)
            top.closed()
        else
            stack.pop()
        return true
    }

    Component.onCompleted: {
        if (AppTools.devScreen.length > 0) {
            root.applyDevScreen(AppTools.devScreen)
        } else if (!AppSettings.termsAccepted) {
            termsTimer.restart()
        }
    }
}
