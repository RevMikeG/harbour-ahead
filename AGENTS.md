# Ahead development guidance

Ahead is a native Sailfish OS navigation application with a specialist map and navigation interface. The maintainer determines scope and approves visual changes.

## Platform references

Consult [mosen's SailfishOS AGENTS.md](https://github.com/moWerk/sailfish-rag/blob/main/SailfishOS/AGENTS.md), [design guide](https://github.com/moWerk/sailfish-rag/blob/main/SailfishOS/design_guide.json), [verified icon inventory](https://github.com/moWerk/sailfish-rag/blob/main/SailfishOS/system_icons.json), [app development findings](https://github.com/moWerk/sailfish-rag/blob/main/SailfishOS/app_development.json), and [Jolla's documentation](https://docs.sailfishos.org/). Credit mosen for prompting the native-interface audit. These are references, not vendored instructions; verify release-specific claims against the actual SDK and device.

## UI boundary

Retain specialist controls, map styling, route geometry, semantic colours, driving legibility, and interaction safety on the map, active navigation and full-screen map previews. Treat standalone screens, including search, planner, route details, public transport, charging, settings, About, and management pages, as native Silica interfaces. Classify hybrid panels by their purpose before changing them; preserve essential map actions and access to route previews.

- Prefer ApplicationWindow, Page, native pageStack, Dialog, PageHeader, SilicaFlickable/ListView, ListItem, BackgroundItem, Label, TextField, switches and native menus as appropriate.
- Use Theme for ordinary page colours, font sizes, margins, spacing and touch targets. Respect ambience and avoid opaque fixed-colour full-page panels. Retain semantic transport line and warning colours with accessible contrast.
- Maximum four pulley items, preferably one to three; contextual secondary actions belong in context menus. Do not hide critical navigation controls behind gestures.
- Use native back, accept and cancel behaviour on ordinary pages. Preserve map gestures without unintended navigation. Keep About under Settings.
- Provide appropriate scroll decorators, empty/loading/error states, keyboard actions and verified icons. Review active cover for useful information and ambience outside active navigation.
- Portrait orientation remains the current application policy.

## Engineering and verification

Current SDK baseline: SailfishOS 5.1.0.11 aarch64. Validate newer supported releases separately. Use Harbour-compatible dependencies, permissions and packaging. Keep credentials, personal paths and private infrastructure out of commits.

Review source and existing platform patterns before implementation. Make small, coherent changes, preserve behaviour and translations, avoid rewriting shared map styling to fix ordinary pages. Verify rendered screens in different ambiences, with long translated labels and keyboard open where appropriate. Record checked and unchecked cases separately; a successful RPM build or Harbour check does not establish runtime correctness. The maintainer performs device testing; do not claim direct device access. Inspect Qt journal output where necessary. Record current state and findings in project documentation.

Never alter a validated release branch during unrelated development. Preserve existing provider functionality, route state, cancellation semantics, map lifecycle and data security. No release or upstream contribution without maintainer approval.
