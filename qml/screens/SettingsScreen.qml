import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

// Native Silica controls embedded in Ahead's existing screen stack.
Item {
    id: root
    signal closed()
    signal signDataRequested()
    signal aboutRequested()
    property string openSection: ""
    function toggleSection(key, section) {
        if (openSection === "voice") VoiceClips.stopRecording()
        openSection = openSection === key ? "" : key
        scrollTarget = section
        settleScroll.restart()
    }
    property var scrollTarget: null
    Timer {
        id: settleScroll
        interval: 60
        onTriggered: {
            if (!root.scrollTarget) return
            var top = root.scrollTarget.y
            if (root.openSection.length && (top < flick.contentY || root.scrollTarget.height > flick.height || top + root.scrollTarget.height > flick.contentY + flick.height))
                flick.contentY = Math.max(0, Math.min(top, flick.contentHeight - flick.height))
        }
    }
    property string keyStatus: ""
    property bool keyOk: false
    property string voiceError: ""
    property string privateStatus: ""
    Connections { target: TrafficIncidents; onPrivateConnectionTested: root.privateStatus = message }

    Connections {
        target: SearchController
        onKeyTested: { root.keyStatus = message; root.keyOk = ok }
    }
    Connections {
        target: VoiceClips
        onError: root.voiceError = message
        onRecordingChanged: if (VoiceClips.recording.length > 0) root.voiceError = ""
    }
    Component.onDestruction: VoiceClips.stopRecording()

    Rectangle { anchors.fill: parent; color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7" }

    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        clip: true
        contentHeight: content.height + Silica.Theme.paddingLarge
        Silica.VerticalScrollDecorator {}

        Column {
            id: content
            width: flick.width
            spacing: Silica.Theme.paddingSmall

            Item {
                width: parent.width
                height: Silica.Theme.itemSizeLarge
                Silica.PageHeader { title: qsTr("Settings") }
                RoundIconButton {
                    anchors.left: parent.left
                    anchors.leftMargin: Silica.Theme.paddingMedium
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "arrow_back"
                    elevation: 0
                    onClicked: root.closed()
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Language")
                iconName: "language"
                expanded: root.openSection === "language"
                onToggleRequested: root.toggleSection("language", sectionItem)
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Interface and voice language")
                    currentIndex: ["system", "en-GB", "en-US", "de-DE", "fr-FR", "es-ES", "it-IT"].indexOf(AppSettings.languagePreference)
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("System language"); onClicked: AppSettings.languagePreference = "system" }
                        Silica.MenuItem { text: "English (UK)"; onClicked: AppSettings.languagePreference = "en-GB" }
                        Silica.MenuItem { text: "English (US)"; onClicked: AppSettings.languagePreference = "en-US" }
                        Silica.MenuItem { text: "Deutsch"; onClicked: AppSettings.languagePreference = "de-DE" }
                        Silica.MenuItem { text: "Français"; onClicked: AppSettings.languagePreference = "fr-FR" }
                        Silica.MenuItem { text: "Español"; onClicked: AppSettings.languagePreference = "es-ES" }
                        Silica.MenuItem { text: "Italiano"; onClicked: AppSettings.languagePreference = "it-IT" }
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    wrapMode: Text.WordWrap
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    text: qsTr("Close and reopen Ahead to apply the selected language. This also changes the navigation voice and routing language.")
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Routing and API keys")
                iconName: "directions"
                expanded: root.openSection === "routing"
                onToggleRequested: root.toggleSection("routing", sectionItem)
                Silica.TextField {
                    id: hereKeyField
                    width: parent.width
                    label: qsTr("HERE API key")
                    placeholderText: qsTr("Paste your key")
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhPreferLatin | Qt.ImhSensitiveData
                    Component.onCompleted: text = AppSettings.hereApiKey
                    Silica.EnterKey.onClicked: { AppSettings.hereApiKey = text; focus = false }
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: Silica.Theme.paddingSmall
                    Silica.Button {
                        text: qsTr("Save key")
                        onClicked: { AppSettings.hereApiKey = hereKeyField.text; hereKeyField.focus = false }
                    }
                    Silica.Button {
                        text: qsTr("Test key")
                        onClicked: {
                            AppSettings.hereApiKey = hereKeyField.text
                            hereKeyField.focus = false
                            SearchController.testKey()
                        }
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    visible: root.keyStatus.length > 0
                    wrapMode: Text.WordWrap
                    color: root.keyOk ? M.good : M.bad
                    text: root.keyStatus
                }
    
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Driving route provider")
                    currentIndex: AppSettings.drivingProvider === "tomtom" ? 1 : 0
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("HERE"); onClicked: AppSettings.drivingProvider = "here" }
                        Silica.MenuItem { text: qsTr("TomTom"); onClicked: AppSettings.drivingProvider = "tomtom" }
                    }
                }
                Silica.TextField {
                    id: tomtomKeyField
                    width: parent.width
                    label: qsTr("TomTom API key")
                    placeholderText: qsTr("Paste your key")
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhPreferLatin | Qt.ImhSensitiveData
                    Component.onCompleted: text = AppSettings.tomtomApiKey
                    Silica.EnterKey.onClicked: { AppSettings.tomtomApiKey = text; focus = false }
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Save TomTom key")
                    onClicked: { AppSettings.tomtomApiKey = tomtomKeyField.text; tomtomKeyField.focus = false }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                    text: qsTr("Entered: %1 characters. Saved: %2 characters.").arg(tomtomKeyField.text.trim().length).arg(AppSettings.tomtomApiKey.length)
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                    text: qsTr("TomTom supports driving routes and traffic. Lane guidance is experimental. HERE remains in use for search. Country-specific toll avoidance is not available with TomTom.")
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Public transport")
                iconName: "directions"
                expanded: root.openSection === "transit"
                onToggleRequested: root.toggleSection("transit", sectionItem)
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Public transport provider")
                    currentIndex: AppSettings.transitProvider === "here" ? 1 : 0
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: "Transitous"; onClicked: AppSettings.transitProvider = "transitous" }
                        Silica.MenuItem { text: "HERE"; onClicked: AppSettings.transitProvider = "here" }
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                    text: AppSettings.transitProvider === "here"
                          ? qsTr("HERE public transport requires your HERE API key in Routing and API keys.")
                          : qsTr("Transitous uses open public transport data and does not require an API key. Coverage and live information vary by operator. Journey coordinates are sent to Transitous when you request a route.")
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Data sources and attribution")
                    onClicked: Qt.openUrlExternally("https://transitous.org/sources/")
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("API usage")
                iconName: "bar_chart"
                expanded: root.openSection === "usage"
                onToggleRequested: root.toggleSection("usage", sectionItem)
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: qsTr("Month: %1 (UTC)").arg(AppSettings.apiUsageMonth)
                    color: Silica.Theme.secondaryColor
                }
                Repeater {
                    model: [
                        {key: "hereSearch", label: qsTr("HERE search")},
                        {key: "hereRouting", label: qsTr("HERE road routing")},
                        {key: "hereTransit", label: qsTr("HERE public transport"), limit: 5000},
                        {key: "hereIncidents", label: qsTr("HERE incidents"), limit: 5000},
                        {key: "hereOther", label: qsTr("HERE other")},
                        {key: "tomtomRouting", label: qsTr("TomTom routing"), limit: 20000},
                        {key: "tomtomIncidents", label: qsTr("TomTom incidents"), limit: 2500},
                        {key: "tomtomOther", label: qsTr("TomTom other")}
                    ]
                    delegate: Silica.DetailItem {
                        width: content.width
                        label: modelData.label
                        value: Number(AppSettings.apiUsage[modelData.key] || 0).toLocaleString(Qt.locale(), "f", 0)
                            + (modelData.limit ? " / " + Number(modelData.limit).toLocaleString(Qt.locale(), "f", 0) : "")
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: qsTr("Counts service requests attempted by Ahead on this device, including failures and retries. Traffic tiles are shown separately below. Base map tiles are not counted. Provider billing totals may differ.")
                    wrapMode: Text.WordWrap
                    color: Silica.Theme.secondaryColor
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                }
                Silica.SectionHeader { text: qsTr("Traffic tile allowances") }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Automatic traffic provider switching")
                    description: qsTr("Prefer TomTom, switch to HERE near the allowance, and stop when neither has room. Routing is unchanged.")
                    checked: AppSettings.automaticTrafficSwitch
                    onClicked: AppSettings.automaticTrafficSwitch = checked
                }
                Silica.DetailItem {
                    width: parent.width
                    label: qsTr("Available traffic overlay provider")
                    value: AppTools.trafficOverlayProvider === "tomtom" ? "TomTom" : AppTools.trafficOverlayProvider === "here" ? "HERE" : qsTr("Unavailable")
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: qsTr("Tile estimates count outgoing requests on this device plus a manually reported starting total. Import dashboard usage before use; other devices and provider billing may differ. A 10,000 reserve is kept for each provider.")
                    wrapMode: Text.WordWrap
                    color: Silica.Theme.secondaryColor
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                }
                Repeater {
                    model: ["tomtom", "here"]
                    delegate: Column {
                        id: budgetRow
                        width: content.width
                        property string provider: modelData
                        property var budget: AppSettings.trafficBudget[provider] || ({})
                        Silica.DetailItem {
                            width: parent.width
                            label: budgetRow.provider === "tomtom" ? qsTr("TomTom traffic tiles") : qsTr("HERE traffic tiles")
                            value: Number(budgetRow.budget.used || 0).toLocaleString(Qt.locale(), "f", 0)
                                + " / " + Number(budgetRow.budget.limit || 0).toLocaleString(Qt.locale(), "f", 0)
                        }
                        Silica.TextField {
                            id: budgetLimit
                            width: parent.width
                            label: qsTr("Monthly allowance")
                            inputMethodHints: Qt.ImhDigitsOnly
                            validator: IntValidator { bottom: 1; top: 2147483647 }
                            text: String(budgetRow.budget.limit || "")
                        }
                        Silica.TextField {
                            id: reportedUsage
                            width: parent.width
                            label: qsTr("Dashboard usage this month")
                            inputMethodHints: Qt.ImhDigitsOnly
                            validator: IntValidator { bottom: 0; top: 2147483647 }
                            text: budgetRow.budget.reported ? String(budgetRow.budget.used) : ""
                        }
                        Silica.Button {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("Save reported usage")
                            enabled: budgetLimit.acceptableInput && reportedUsage.acceptableInput
                            onClicked: {
                                if (AppSettings.saveTrafficBudget(budgetRow.provider, Number(budgetLimit.text), Number(reportedUsage.text))) {
                                    budgetLimit.focus = false
                                    reportedUsage.focus = false
                                    budgetLimit.text = Qt.binding(function() { return String(budgetRow.budget.limit || "") })
                                    reportedUsage.text = Qt.binding(function() { return budgetRow.budget.reported ? String(budgetRow.budget.used) : "" })
                                }
                            }
                        }
                    }
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("EV charging")
                iconName: "bolt"
                expanded: root.openSection === "ev"
                onToggleRequested: root.toggleSection("ev", sectionItem)
                Silica.TextField {
                    id: chargingKeyField
                    width: parent.width
                    label: qsTr("Open Charge Map API key")
                    placeholderText: qsTr("Paste your key")
                    echoMode: TextInput.Password
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhSensitiveData
                    Component.onCompleted: text = AppSettings.chargingApiKey
                    Silica.EnterKey.onClicked: { AppSettings.chargingApiKey = text; focus = false }
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Save charging key")
                    onClicked: { AppSettings.chargingApiKey = chargingKeyField.text; chargingKeyField.focus = false }
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("EV charging map layer")
                    description: qsTr("Show charging stations independently of traffic.")
                    checked: AppSettings.chargingLayer
                    onClicked: AppSettings.chargingLayer = checked
                }
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Preferred connector")
                    currentIndex: Math.max(0,[0,2,25,33,1].indexOf(AppSettings.chargingConnector))
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("Any connector"); onClicked: AppSettings.chargingConnector = 0 }
                        Silica.MenuItem { text: "CHAdeMO"; onClicked: AppSettings.chargingConnector = 2 }
                        Silica.MenuItem { text: "Type 2"; onClicked: AppSettings.chargingConnector = 25 }
                        Silica.MenuItem { text: "CCS Combo 2"; onClicked: AppSettings.chargingConnector = 33 }
                        Silica.MenuItem { text: "Type 1 (J1772)"; onClicked: AppSettings.chargingConnector = 1 }
                    }
                }
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Minimum charging power")
                    currentIndex: Math.max(0,[0,7,22,50,100,150,250].indexOf(AppSettings.chargingMinPower))
                    menu: Silica.ContextMenu {
                        Repeater {
                            model: [0,7,22,50,100,150,250]
                            Silica.MenuItem {
                                text: modelData === 0 ? qsTr("Any power") : qsTr("%1 kW").arg(modelData)
                                onClicked: AppSettings.chargingMinPower = modelData
                            }
                        }
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                    text: qsTr("Charging information is supplied by Open Charge Map and its data contributors. Reported status may not reflect live availability. Check access and compatibility before travelling.")
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Maps and appearance")
                iconName: "map"
                expanded: root.openSection === "maps"
                onToggleRequested: root.toggleSection("maps", sectionItem)
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Map provider")
                    currentIndex: AppSettings.mapProvider === "here" ? 1 : AppSettings.mapProvider === "auto" ? 2 : 0
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("OpenFreeMap"); onClicked: AppSettings.mapProvider = "openfreemap" }
                        Silica.MenuItem { text: qsTr("HERE"); onClicked: AppSettings.mapProvider = "here" }
                        Silica.MenuItem { text: qsTr("Automatic"); onClicked: AppSettings.mapProvider = "auto" }
                    }
                }
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Vector map label density")
                    currentIndex: AppSettings.mapLabels === "minimal" ? 0 : AppSettings.mapLabels === "detailed" ? 2 : 1
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("Minimal"); onClicked: AppSettings.mapLabels = "minimal" }
                        Silica.MenuItem { text: qsTr("Normal"); onClicked: AppSettings.mapLabels = "normal" }
                        Silica.MenuItem { text: qsTr("Detailed"); onClicked: AppSettings.mapLabels = "detailed" }
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                    text: qsTr("OpenFreeMap uses free vector tiles. Minimal reduces repeated road labels and hides points of interest. Traffic uses the selected driving provider and its API key. Automatic uses HERE in flat view and OpenFreeMap in 3D.")
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Traffic map overlay")
                    description: qsTr("Show live traffic on the map using the selected driving provider.")
                    checked: AppSettings.traffic
                    onClicked: AppSettings.traffic = checked
                }
                Silica.TextSwitch {
                    text: qsTr("Traffic incidents")
                    description: qsTr("Show incident symbols and warnings independently of the map traffic overlay.")
                    checked: AppSettings.trafficIncidents
                    onClicked: AppSettings.trafficIncidents = checked
                }
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Map theme (day or night)")
                    currentIndex: AppSettings.theme === "light" ? 1 : AppSettings.theme === "dark" ? 2 : 0
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("Auto"); onClicked: AppSettings.theme = "auto" }
                        Silica.MenuItem { text: qsTr("Day"); onClicked: AppSettings.theme = "light" }
                        Silica.MenuItem { text: qsTr("Night"); onClicked: AppSettings.theme = "dark" }
                    }
                }
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Units")
                    currentIndex: AppSettings.units === "imperial" ? 1 : 0
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("Metric"); onClicked: AppSettings.units = "metric" }
                        Silica.MenuItem { text: qsTr("Imperial"); onClicked: AppSettings.units = "imperial" }
                    }
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Custom traffic server")
                iconName: "dns"
                expanded: root.openSection === "traffic"
                onToggleRequested: root.toggleSection("traffic", sectionItem)
                Silica.TextField {
                    id: privateUrl; width: parent.width; label: qsTr("Server URL")
                    Component.onCompleted: text = AppSettings.privateTrafficUrl
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly
                }
                Silica.TextField {
                    id: privateId; width: parent.width; label: qsTr("Access ID (optional)")
                    Component.onCompleted: text = AppSettings.privateTrafficId
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhSensitiveData
                }
                Silica.TextField {
                    id: privatePassword; width: parent.width; label: qsTr("Access secret (optional)")
                    echoMode: revealPrivate.checked ? TextInput.Normal : TextInput.Password
                    Component.onCompleted: text = AppSettings.privateTrafficPassword
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhSensitiveData
                }
                Silica.TextSwitch { id: revealPrivate; text: qsTr("Show password"); checked: false }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Save traffic server")
                    onClicked: root.privateStatus = AppSettings.savePrivateTraffic(privateUrl.text, privateId.text, privatePassword.text) ? qsTr("Saved") : qsTr("Invalid settings")
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Test connection")
                    onClicked: {
                        if (AppSettings.savePrivateTraffic(privateUrl.text, privateId.text, privatePassword.text)) {
                            root.privateStatus = qsTr("Testing...")
                            TrafficIncidents.testPrivateConnection()
                        } else root.privateStatus = qsTr("Invalid settings")
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x
                    text: root.privateStatus; wrapMode: Text.WordWrap
                }
                Silica.TextSwitch {
                    text: qsTr("Enable custom traffic server")
                    checked: AppSettings.privateTrafficEnabled
                    onClicked: { AppSettings.privateTrafficEnabled = checked; checked = Qt.binding(function(){ return AppSettings.privateTrafficEnabled }) }
                }
                Silica.TextSwitch {
                    enabled: AppSettings.privateTrafficEnabled
                    text: qsTr("Private provider only for incidents")
                    description: qsTr("Use your private provider instead of TomTom and HERE incident requests. Routing and map traffic are unchanged.")
                    checked: AppSettings.openIncidentsOnly
                    onClicked: AppSettings.openIncidentsOnly = checked
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Navigation")
                iconName: "directions_car"
                expanded: root.openSection === "nav"
                onToggleRequested: root.toggleSection("nav", sectionItem)
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Faster routes (HERE & TomTom)")
                    currentIndex: AppSettings.trafficReroute === "off" ? 0 : AppSettings.trafficReroute === "auto" ? 2 : 1
                    menu: Silica.ContextMenu {
                        Silica.MenuItem { text: qsTr("Off"); onClicked: AppSettings.trafficReroute = "off" }
                        Silica.MenuItem { text: qsTr("Offer faster route"); onClicked: AppSettings.trafficReroute = "offer" }
                        Silica.MenuItem { text: qsTr("Automatic"); onClicked: AppSettings.trafficReroute = "auto" }
                    }
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("3D view while driving")
                    description: qsTr("Tilted map with 3D buildings")
                    checked: AppSettings.view3d
                    onClicked: AppSettings.view3d = checked
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Journey bar")
                    description: qsTr("Show route progress and upcoming congestion on the right of the map.")
                    checked: AppSettings.journeyBar
                    onClicked: AppSettings.journeyBar = checked
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Current road name")
                    description: qsTr("Show the road you are driving on. Uses HERE lookups when route data is unavailable.")
                    checked: AppSettings.currentRoadPanel
                    onClicked: AppSettings.currentRoadPanel = checked
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Vibrate on navigation prompts")
                    checked: AppSettings.vibration
                    onClicked: AppSettings.vibration = checked
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Spoken navigation")
                    description: NavigationSpeech.available ? qsTr("Built-in offline PicoTTS voice guidance") : qsTr("Bundled PicoTTS voice resources are unavailable in this build.")
                    checked: AppSettings.voiceGuidance
                    onClicked: AppSettings.voiceGuidance = checked
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Test navigation voice")
                    enabled: NavigationSpeech.available && AppSettings.voiceGuidance
                    onClicked: NavigationSpeech.say(qsTr("Turn left in two hundred metres."), AppSettings.lang)
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Warnings while driving")
                iconName: "warning"
                expanded: root.openSection === "warnings"
                onToggleRequested: root.toggleSection("warnings", sectionItem)
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Show the speed limit of the road")
                    checked: AppSettings.speedLimitSign
                    onClicked: AppSettings.speedLimitSign = checked
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Overspeed warning")
                    description: qsTr("Turns the speed limit sign red at 3 mph or 5 km/h above the limit.")
                    checked: AppSettings.overspeedWarning
                    onClicked: AppSettings.overspeedWarning = checked
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Overspeed warning sound")
                    enabled: AppSettings.overspeedWarning
                    checked: AppSettings.overspeedSound
                    onClicked: AppSettings.overspeedSound = checked
                }
                Silica.TextSwitch {
                    width: parent.width
                    text: qsTr("Speed camera alerts")
                    description: qsTr("Warning about speed cameras while driving is banned in some countries, for example Germany and Switzerland. You are responsible for using this lawfully. Warnings come from OpenStreetMap data and can be incomplete.")
                    checked: AppSettings.speedCameras
                    onClicked: AppSettings.speedCameras = checked
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Speed limits & camera data")
                    onClicked: root.signDataRequested()
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    color: Silica.Theme.secondaryColor
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    text: SignPacks.installedCount > 0
                        ? qsTr("%n country downloaded", "", SignPacks.installedCount)
                        : qsTr("Download the countries you drive in for offline speed limits and speed camera alerts.")
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("Voice warnings")
                iconName: "volume_up"
                expanded: root.openSection === "voice"
                visible: VoiceClips.available
                onToggleRequested: root.toggleSection("voice", sectionItem)
                Column {
                    width: parent.width
                    visible: VoiceClips.available
                    spacing: Silica.Theme.paddingMedium
                    Silica.Label {
                        x: Silica.Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        wrapMode: Text.WordWrap
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        color: Silica.Theme.secondaryColor
                        text: qsTr("Your voice: record a short phrase for each warning. It plays when the sign is ahead, and music is turned down meanwhile.")
                    }
                    Repeater {
                        model: [
                            {"kind": "camera", "label": qsTr("Speed camera")}
                        ]
                        delegate: Column {
                            id: voiceRow
                            width: content.width
                            spacing: Silica.Theme.paddingSmall
                            readonly property bool has: VoiceClips.revision >= 0 && VoiceClips.has(modelData.kind)
                            readonly property bool recording: VoiceClips.recording === modelData.kind
                            Silica.Label {
                                x: Silica.Theme.horizontalPageMargin
                                width: parent.width - 2 * x
                                text: modelData.label + " — " + (voiceRow.recording ? qsTr("Recording... tap to stop") : voiceRow.has ? qsTr("Recorded") : qsTr("Not recorded"))
                                wrapMode: Text.WordWrap
                            }
                            Row {
                                anchors.horizontalCenter: parent.horizontalCenter
                                spacing: Silica.Theme.paddingSmall
                                RoundIconButton {
                                    elevation: 0
                                    iconName: voiceRow.recording ? "stop" : "mic"
                                    iconColor: voiceRow.recording ? M.bad : M.ink
                                    onClicked: {
                                        if (voiceRow.recording) VoiceClips.stopRecording()
                                        else VoiceClips.startRecording(modelData.kind)
                                    }
                                }
                                RoundIconButton {
                                    elevation: 0
                                    enabled: voiceRow.has && !voiceRow.recording
                                    opacity: enabled ? 1 : 0.35
                                    iconName: "play_arrow"
                                    onClicked: VoiceClips.play(modelData.kind)
                                }
                                RoundIconButton {
                                    elevation: 0
                                    enabled: voiceRow.has && !voiceRow.recording
                                    opacity: enabled ? 1 : 0.35
                                    iconName: "delete"
                                    onClicked: VoiceClips.remove(modelData.kind)
                                }
                            }
                        }
                    }
                    Silica.Label {
                        x: Silica.Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        visible: root.voiceError.length > 0
                        wrapMode: Text.WordWrap
                        color: M.bad
                        text: root.voiceError
                    }
                }
            }

            SettingsSection {
                width: parent.width
                sectionTitle: qsTr("About Ahead")
                iconName: "info"
                expanded: root.openSection === "about"
                onToggleRequested: root.toggleSection("about", sectionItem)
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("About Ahead")
                    onClicked: root.aboutRequested()
                }
            }
        }
    }
}
