# Legacy platform audit — 1.2.1-27

Scope: first-party platform code and known call sites on feature/silica-native-pages. This is a targeted review, not an exhaustive whole-tree reference proof.

1.2.1-26 removed VoiceClips, an Android-only recorder and player whose Sailfish implementation was a no-op.
1.2.1-27 removes AppTools.cpp Android JNI screen wake, vibration, notification and window inset code, and its declarations. Native Nemo KeepAlive/DisplayBlanking/Notifications and QtFeedback remain. MapView now uses the previous Sailfish GPS policy directly (100 m maximum accuracy, satellite positioning). The map alert chip retains its previous Sailfish position (Android inset was zero).

Keep PicoTTS, MapLibre, their licences and upstream source intact. Keep Qt Multimedia and Audio permission for playback. Retain active navigation specialist controls and map ScreenStack. No dependency or permission reduction without evidence.

ManageStopsScreen and ModeTabs are candidates for further reference review, not removed here. Historical translations and release notes retained. SDK compilation, Harbour validation and runtime testing pending. To verify exact branch locally, run git grep -nEi 'Q_OS_ANDROID|QJni|QAndroid|QNativeInterface|VoiceClips|AppTools\.(android|insetTop|insetBottom|insetLeft|insetRight|refreshInsets|setKeepScreenOn|vibrate|notify)' -- src qml harbour-ahead.pro rpm tests .github and git grep -nE 'ManageStopsScreen|ModeTabs' -- qml src tests tools rpm harbour-ahead.pro. Review matches before deleting any files.

## 1.2.2-1 follow-up

Maintainer reported 17/17 device checks and successful Harbour validation on 1.2.1-27. Branch-local git grep returned no legacy Android matches and only the ModeTabs qmldir registration for the two obsolete component names. Remove ManageStopsScreen.qml and ModeTabs.qml and its registration. Add RPM build guard. Regression validation of 1.2.2-1 pending.
