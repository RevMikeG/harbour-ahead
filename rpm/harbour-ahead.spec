Name:       harbour-ahead

Summary:    Ahead navigation and trip planner
Version:    1.3.0
Release:    8
License:    GPL-3.0-or-later
URL:        https://github.com/RevMikeG/harbour-ahead
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   qt5-qtpositioning
Requires:   qml(QtPositioning)
Requires:   qt5-qtgraphicaleffects
Requires:   qt5-qtmultimedia
Requires:   qt5-qtmultimedia-plugin-audio-pulseaudio
Requires:   qt5-qtdeclarative-import-multimedia
%ifnarch aarch64
Requires:   mapboxgl-qml
%endif
BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(Qt5Multimedia)
BuildRequires:  pkgconfig(Qt5Concurrent)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Positioning)
BuildRequires:  pkgconfig(Qt5Test)
BuildRequires:  desktop-file-utils

# Internal QML modules are not public RPM capabilities.
%global __provides_exclude_from ^%{_datadir}/%{name}/(qml|lib)/.*$
# The aarch64 RPM contains its own QMapLibre and MapboxMap module.
%ifarch aarch64
%global __requires_exclude ^(libQMapLibre\\.so\\.3.*|qml\\(MapboxMap\\).*)$
%endif

%description
Ahead provides navigation and multimodal trip planning for Sailfish OS.
Native navigation and multimodal journey planning for Sailfish OS.
It is a fork of Driver.

%package fixtures
Summary:    Sample HERE API responses for %{name} UI development and screenshots
Requires:   %{name} = %{version}-%{release}

%description fixtures
Local JSON fixtures that let %{name} run its whole UI without a HERE API key,
via the --fixtures command-line flag. Not needed for normal use.

%prep
%setup -q -n %{name}-%{version}

%build
# Reject stale application version metadata before compiling.
grep -Fx '#define APP_VERSION "%{version}-%{release}"' src/AppVersion.h
grep -Fx 'VERSION = %{version}' harbour-ahead.pro

# Prevent reintroduction of removed platform backends or obsolete screens.
for obsolete in src/VoiceClips.cpp src/VoiceClips.h src/AppTools.cpp qml/screens/ManageStopsScreen.qml qml/components/ModeTabs.qml; do
    if [ -e "$obsolete" ]; then
        echo "ERROR: obsolete source present: $obsolete"
        exit 1
    fi
done
if grep -Eq '^ModeTabs[[:space:]]' qml/components/qmldir; then
    echo "ERROR: obsolete QML registration"
    exit 1
fi

%qmake5

# Rebuild cleanly.
make clean
rm -f harbour-ahead

%make_build


%install
%qmake5_install

# Install the complete tracked QML tree explicitly, including JavaScript
# imports and qmldir metadata. Do not rely on implicit SDK file discovery.
find qml -type f \( -name '*.qml' -o -name '*.js' -o -name qmldir \) -print | while IFS= read -r f; do
    install -Dm 0644 "$f" "%{buildroot}%{_datadir}/%{name}/$f" || exit 1
done || exit 1
for f in qml/theme/Icons.js qml/theme/Fmt.js qml/theme/qmldir qml/harbour-ahead.qml qml/AppRoot.qml; do
    test -s "%{buildroot}%{_datadir}/%{name}/$f" || exit 1
done

# The standard package must retain the complete traffic accounting UI and backend.
grep -Fq 'Traffic tile allowances' "%{buildroot}%{_datadir}/%{name}/qml/screens/SettingsScreen.qml"
grep -Fq 'AppSettings.trafficBudget' "%{buildroot}%{_datadir}/%{name}/qml/screens/SettingsScreen.qml"
grep -Fq 'AppSettings.saveTrafficBudget' "%{buildroot}%{_datadir}/%{name}/qml/screens/SettingsScreen.qml"
grep -Fq 'AppSettings.automaticTrafficSwitch' "%{buildroot}%{_datadir}/%{name}/qml/screens/SettingsScreen.qml"
grep -Fq 'Navigator.journeyBarIncidents' "%{buildroot}%{_datadir}/%{name}/qml/screens/NavigationScreen.qml"
grep -aFq 'request eligibility' "%{buildroot}%{_bindir}/%{name}"
grep -Fq 'privateTrafficEnabled' "%{buildroot}%{_datadir}/%{name}/qml/screens/SettingsScreen.qml"
echo "Ahead recovery package feature checks: PASS"

for lang in de fr es it; do
    test -s "%{buildroot}%{_datadir}/%{name}/translations/harbour-ahead_$lang.qm" || exit 1
done

%ifarch aarch64
# Fail rather than produce an RPM missing its private map renderer.
install -Dm 0644 private-map/lib/libQMapLibre.so.3 %{buildroot}%{_datadir}/%{name}/lib/libQMapLibre.so.3
for file in qmldir MapboxMapGestureArea.qml libqmlmapboxglplugin.so; do
    install -Dm 0644 "private-map/qml/MapboxMap/$file" "%{buildroot}%{_datadir}/%{name}/qml/MapboxMap/$file"
done
if [ -d private-map/licenses ]; then
    mkdir -p %{buildroot}%{_datadir}/%{name}/licenses/map-renderer
    cp -a private-map/licenses/. %{buildroot}%{_datadir}/%{name}/licenses/map-renderer/
    find %{buildroot}%{_datadir}/%{name}/licenses/map-renderer -type d -exec chmod 0755 {} +
    find %{buildroot}%{_datadir}/%{name}/licenses/map-renderer -type f -exec chmod 0644 {} +
fi
install -Dm 0644 docs/MAPPING-LICENSES.md %{buildroot}%{_datadir}/%{name}/licenses/MAPPING-LICENSES.md
%endif

# Recovery regression guard: accounting must survive packaging.
settings_qml="%{buildroot}%{_datadir}/%{name}/qml/screens/SettingsScreen.qml"
for token in trafficBudget saveTrafficBudget automaticTrafficSwitch trafficOverlayProvider; do
    grep -Fq "$token" "$settings_qml" || { echo "ERROR: missing traffic settings: $token"; exit 1; }
done
strings "%{buildroot}%{_bindir}/%{name}" > ahead-recovery-audit.txt
grep -Fq 'Traffic incidents: request eligibility' ahead-recovery-audit.txt || exit 1
grep -Fq 'Traffic incidents: route matching received=' ahead-recovery-audit.txt || exit 1
grep -Fq 'AppSettings.privateTrafficEnabled' "$settings_qml" || exit 1
rm -f ahead-recovery-audit.txt

# Runtime authentication support is allowed; personal deployment details are not.
strings "%{buildroot}%{_bindir}/%{name}" > ahead-binary-audit.txt || exit 1
if grep -Fi 'traffic.thegreens.uk' ahead-binary-audit.txt; then
    echo "ERROR: Personal server hostname embedded"
    exit 1
fi
rm -f ahead-binary-audit.txt

# Strip only the packaged executable; retain the local build for debugging.
%{__strip} --strip-unneeded %{buildroot}%{_bindir}/%{name}

install -Dm 0644 LICENSE %{buildroot}%{_datadir}/%{name}/LICENSE
install -Dm 0644 COPYRIGHT %{buildroot}%{_datadir}/%{name}/COPYRIGHT
if [ -f third_party/picotts/COPYING ]; then
    for notice in COPYING NOTICE UPSTREAM-README.md UPSTREAM-REVISION; do
        install -Dm 0644 "third_party/picotts/$notice" "%{buildroot}%{_datadir}/%{name}/licenses/picotts/$notice"
    done
fi


desktop-file-install --delete-original       \
  --dir %{buildroot}%{_datadir}/applications             \
   %{buildroot}%{_datadir}/applications/*.desktop

%check
%qmake5 tests/tests.pro
make clean
rm -f tst_driver
%make_build
./tst_driver

mkdir -p .build/valhalla-tests
pushd .build/valhalla-tests
%qmake5 ../../tests/valhalla/valhalla.pro
%make_build
./tst_valhalla
popd


# Normalise installed application resource permissions.
# Restored source trees may contain restrictive 0700/0600 modes.
appdir="%{buildroot}%{_datadir}/%{name}"

find "$appdir" -type d -exec chmod 0755 {} + || exit 1
find "$appdir" -type f -exec chmod a+r {} + || exit 1

# Validate permissions independently of the build user's access.
bad_dirs=$(find "$appdir" -type d ! -perm -0055 -print)
bad_files=$(find "$appdir" -type f ! -perm -0044 -print)

if [ -n "$bad_dirs" ] || [ -n "$bad_files" ]; then
    echo "ERROR: inaccessible application resources"
    echo "$bad_dirs"
    echo "$bad_files"
    exit 1
fi

test -s "$appdir/qml/harbour-ahead.qml" || exit 1
test -s "$appdir/qml/AppRoot.qml" || exit 1
test -s "$appdir/qml/screens/JourneyManager.qml" || exit 1
test -s "$appdir/qml/screens/RailwaySearchScreen.qml" || exit 1
test -s "$appdir/qml/screens/RailwayJourneyScreen.qml" || exit 1

test -s "$appdir/assets/picotts/voices/en-GB_kh0_sg.bin" || exit 1
test -s "$appdir/assets/picotts/voices/en-GB_ta.bin" || exit 1

echo "PASS: application resource permissions"

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%exclude %{_datadir}/%{name}/fixtures
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%files fixtures
%defattr(-,root,root,-)
%{_datadir}/%{name}/fixtures

%changelog
* Tue Dec 15 2026 RevMikeG - 1.2.3-1
- Limit journey bar reports to one upcoming speed restriction and one other active traffic report.
- Preserve underlying incident matching and spoken warnings.

* Mon Dec 14 2026 RevMikeG - 1.2.2-3
- Use a Sailfish-style glowing back indicator in map preview banners.
- Retain the existing banner-only return gesture and map interactions.

* Mon Dec 14 2026 RevMikeG - 1.2.2-2
- Replace route and service map preview back arrows with banner-only rightward return swipes.
- Keep map panning, pinch zoom and existing preview state restoration independent.

* Mon Dec 14 2026 RevMikeG - 1.2.2-1
- Prepare the next public release with native Silica pages and active cover.
- Add multimodal planning, public transport boards and service details.
- Retain multiple driving stops, passenger safeguards, charging and route previews.
- Remove dormant Android recording and platform backends and obsolete QML components.
- Preserve private mapping renderer packaging and upstream licence notices.

* Sun Dec 13 2026 RevMikeG - 1.1.0-8
- Stable 1.1.0: multiple stops, active journey editing, EV charging and collapsible Settings.
- Preserve upstream credits in legal notices and clarify Ahead identity.
- Include charging data attribution and correct privacy documentation.
- Release number supersedes RC1 for normal RPM upgrades.

* Sun Dec 13 2026 RevMikeG - 1.1.0-4
- Remove persistent observed-road traffic card; retain selected incident details.
- Dismiss unanswered passenger confirmation after ten seconds.
* Sun Dec 13 2026 RevMikeG - 1.1.0-3
- Alpha 2: map point selection, active journey management and passenger confirmation.
* Sun Dec 13 2026 RevMikeG - 1.1.0-2
- Refine journey planner layout and restore saved places in all journey selectors.
* Sun Dec 13 2026 RevMikeG - 1.1.0-1
- Alpha 1: ordered driving via points and waypoint-preserving rerouting.

* Sat Dec 12 2026 RevMikeG - 1.0.0-1
- First stable release based on 0.9.6-14.
- Separate traffic map overlays from incident collection and journey bar markers.
- Retain HERE roundabout guidance, rerouting fixes and independent traffic feeds.

* Thu Dec 10 2026 RevMikeG - 0.9.6-7
- Display direction-compatible private National Highways closures, speed restrictions and message signs in the journey bar.
- Add non-modal approaching-information previews and conservative closure report deduplication.
- Cache route-matched reports and invalidate traffic data on replacement routes.
- Add regression coverage for deduplication, journey progress and cache invalidation.

* Wed Dec 9 2026 RevMikeG - 0.9.6-6
- Improve reroute recovery and GPS heading validation for HERE and TomTom.
- Add country-scoped place search, automatic country detection and temporary search caching.
- Unify directional manoeuvre symbols and improve roundabout exit guidance.
- Retain TomTom lane assistance; HERE lane assistance remains pending verified data.

* Wed Dec 9 2026 RevMikeG - 0.9.6-5
- Integrate opt-in private National Highways information overlays.

* Wed Dec 9 2026 RevMikeG - 0.9.6-3
- Use a single standard build with opt-in configurable traffic servers and optional authentication.

* Tue Dec 8 2026 RevMikeG - 0.9.6-2
- Recover independent incident retrieval and diagnostics, bound repetitive rerouting and reverse geocoding, and enforce traffic packaging checks.

* Thu Dec 3 2026 RevMikeG - 0.9.5-13
- Use Ahead road-data release and generate camera-only sign packs.

* Thu Dec 3 2026 RevMikeG - 0.9.5-12.1
- Fix Qt signals macro collision and older Qt epoch conversion.

* Thu Dec 3 2026 RevMikeG - 0.9.5-12
- Add private UK motorway signal and road-specific fused traffic information panel.

* Thu Dec 3 2026 RevMikeG - 0.9.5-11
- Add opt-in authenticated private incident provider with no default server.

* Thu Dec 3 2026 RevMikeG - 0.9.5-10
- Add Ahead Open Traffic country snapshot fallback and open-only incident setting.

* Thu Dec 3 2026 RevMikeG - 0.9.5-9
- Add HERE incident fallback, independent usage cap and provider cooldown.

* Thu Dec 3 2026 RevMikeG - 0.9.5-8
- Add conservative free-drive incident preview and lower-priority guided incident speech.

* Thu Dec 3 2026 RevMikeG - 0.9.5-7.1
- Explicitly install QML JavaScript imports and module metadata; verify essential startup files.

* Thu Dec 3 2026 RevMikeG - 0.9.5-7
- Show direction-compatible incident clusters on the journey bar with temporary details.

* Thu Dec 3 2026 RevMikeG - 0.9.5-6
- Add experimental TomTom incident retrieval, separate monthly request counter and expiry.

* Thu Dec 3 2026 RevMikeG - 0.9.5-5
- Prepare independent Ahead road-data generation and improve pack geometry.

* Thu Dec 3 2026 RevMikeG - 0.9.5-4
- Reject ambiguous speed limits and tighten route matching for speed-limit display.

* Thu Dec 3 2026 RevMikeG - 0.9.5-3
- Display current road name during navigation and free drive.

* Wed Dec 2 2026 RevMikeG - 0.9.5-2
- Show the next 50 miles of traffic with a fixed final-mile arrival scale.

* Wed Dec 2 2026 RevMikeG - 0.9.5-1
- Constrain transport tabs and route summaries to available screen width.

* Wed Dec 2 2026 RevMikeG - 0.9.4-4
- Remove obsolete green cycling route; retain HERE fastest and shortest.

* Tue Dec 1 2026 RevMikeG - 0.9.4-3
- Adopt the Sailfish launcher icon template and update all icon sizes.
- Fix ARMv7 qreal type mismatches in journey traffic calculations.

* Tue Dec 1 2026 RevMikeG - 0.9.4-2
- Add persistent interface and navigation language preference, applied at restart.
- Add German, French, Spanish and Italian translation catalogues.

* Tue Dec 1 2026 RevMikeG - 0.9.4-1
- Start 0.9.4 development; remove stale compile-time version fallback.
- Check runtime version metadata against RPM version during every build.

* Tue Dec 1 2026 RevMikeG - 0.9.3-4
- Refresh About Ahead beta version display, component credits and release/support links.

* Tue Dec 1 2026 RevMikeG - 0.9.3-3
- Show uncongested remaining journey bar in green; retain orange/red congestion and completed-route shading.

* Tue Dec 1 2026 RevMikeG - 0.9.3-2
- Instantiate the native DisplayBlanking QML object and bind its property directly.

* Tue Dec 1 2026 RevMikeG - 0.9.3-1
- Keep display blanking inhibited for the foreground navigation session, including transient routing states.
- Apply the native display prevention request explicitly.

* Tue Dec 1 2026 RevMikeG - 0.9.2-1
- First public beta milestone for ARM64.
- Retain native Sailfish typography, offline speech, saved destinations, GPS recovery and private mapping engine.
- Previous build passed Harbour validation; beta build requires fresh validation.

* Tue Dec 1 2026 RevMikeG - 0.9.1-19.2
- Package a private aarch64 mapping engine for local Harbour testing.

* Tue Dec 1 2026 RevMikeG - 0.9.1-19.2
- Use a numeric RPM release suffix for Harbour validation.

* Tue Dec 1 2026 RevMikeG - 0.9.1-19a
- Play synthesized PCM WAV speech with QSoundEffect and allowed audio packages.
- Retain explicit map renderer dependency until private packaging is resolved.

* Tue Dec 1 2026 RevMikeG - 0.9.1-19
- Align positioning, keepalive and haptics imports with documented Harbour APIs.
- Preserve existing permissions and map renderer pending RPM validation.

* Tue Dec 1 2026 RevMikeG - 0.9.1-18
- Pause road guidance on stale GPS fixes and resume on fresh fixes.
- Retain the route after network failures and retry with bounded backoff.
- Distinguish missing connectivity from TomTom API errors.

* Tue Dec 1 2026 RevMikeG - 0.9.1-17
- Show Home, Work and saved places before recent destinations when planning a journey.
- Open the destination picker with an empty search and retain normal live search.

* Tue Dec 1 2026 RevMikeG - 0.9.1-16a
- Restore Fira Sans specifically for navigation guidance and road signs.

* Tue Dec 1 2026 RevMikeG - 0.9.1-16
- Use Sailfish system typography and native interface icons where available.
- Preserve specialist navigation glyphs and remove the obsolete Driver logo.

* Tue Dec 1 2026 RevMikeG - 0.9.1-15
- Fit location card Home, Work and Save actions within the card width.

* Tue Dec 1 2026 RevMikeG - 0.9.1-14
- Integrate optional bundled PicoTTS source and voices for local testing.
- Synthesize on a single worker thread and play through Qt Multimedia without external processes.

* Tue Dec 1 2026 RevMikeG - 0.9.1-13
- Detect PicoTTS and play its generated WAV files through Qt Multimedia.
- Retain eSpeak fallback and stop stale speech on mute or new instructions.

* Tue Dec 1 2026 RevMikeG - 0.9.1-12
- Add optional offline eSpeak voice guidance, repeat instruction and voice test.
- Prefer the most urgent maneuver announcement when several thresholds are crossed together.

* Tue Dec 1 2026 RevMikeG - 0.9.1-11
- Halve journey bar width and remove redundant arrival time and remaining distance.
- Show only distance to upcoming congestion in miles or kilometres.

* Tue Dec 1 2026 RevMikeG - 0.9.1-10
- Refresh HERE routes using route handles and compare faster routes on the existing five-minute schedule.
- Update ETA, current delay and journey bar from the actual route before offering alternatives.

* Tue Dec 1 2026 RevMikeG - 0.9.1-9
- Add optional distance-based journey bar with route progress and upcoming congestion.
- Refresh congestion ranges from compatible TomTom reference routes without extra requests.

* Tue Dec 1 2026 RevMikeG - 0.9.1-8
- Reduce automatic zoom settling when slowing down to two seconds, retaining ten seconds when speeding up.
- Rename country downloads to Speed limits & camera data and update help text.

* Tue Dec 1 2026 RevMikeG - 0.9.1-7
- Add configurable overspeed warning with hysteresis and single offline ding.

* Tue Dec 1 2026 RevMikeG - 0.9.1-6
- Remove STOP and Give Way alerts, settings and voice recording options.
- Preserve speed camera alerts, speed limits and existing country pack compatibility.

* Tue Dec 1 2026 RevMikeG - 0.9.1-5
- Show current delay from the latest TomTom reference-route traffic check.
- Clear the displayed delay when TomTom reports zero delay.

* Tue Dec 1 2026 RevMikeG - 0.9.1-4
- Refresh remaining journey time and ETA from TomTom's reconstructed reference route, including single-route responses.
- Retain the refreshed estimate across GPS updates; reset on route replacement.

* Tue Dec 1 2026 RevMikeG - 0.9.1-3
- Add ten-second arrival confirmation and immediate car free-drive transition.
- Centralise foreground display blanking management across navigation and free drive.

* Mon Nov 30 2026 RevMikeG - 0.9.1-2
- Suppress general traffic tiles in pitched driving views; retain route congestion colouring and flat-map traffic.
- Include arrival GPS and camera pause fix.

* Mon Nov 30 2026 RevMikeG - 0.9.1-1
- Correct Harbour package metadata and private QML provides.
- Install licence and copyright in the private application directory.
- Remove Driver package replacement declaration.
