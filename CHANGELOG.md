# Changelog
## 0.4.66 — Public release

- Add Mirror Memory management directly in YouTube Settings: thumbnails, titles, creators, local search, single swipe-to-clear, multi-selection, and clear-all.
- Keep saved preferences independent of active playback state.
- Show the total remembered video count in the search placeholder, updated when memories are removed.
- Preserve tested native list behavior and remove development-only probes and log exports.
- Use VERSION as the single source for versioned build filenames and GitHub Actions artifact names.
- Revise the bilingual project README and update the project's copyright attribution.

## 0.4.66-dev

- Keep the live total count in the search placeholder only; restore the native category description to nil. Remove the temporary entry probe and its export gestures. Preserve conditional startup retry termination and all tested memory management behavior.

## 0.4.65-dev

- Show total remembered video count in the search placeholder; test the native category description. Stop scheduling startup retries after all required startup hooks report ready. Temporary bounded entry interface report via two-finger tap on the search box or long-press Select.

## 0.4.64-dev

- Keep native textButton toggles, now text-only; retain blue/white palette and red Clear with trash symbol and dynamic count.
- Remove development-only probes, logging, mode switches and the old UIKit management page; rename retained production helpers. Preserve fixed swipe-dismiss behavior and native empty-state handling.

## 0.4.63-dev

- Return all floating controls to native textButton, using symbol plus text and fixed blue (#1689E6) on white text in both themes, red Clear (#FF0033). Three buttons: right Select/Exit and middle Select All/Cancel as native normal/selected content configured once; fixed width across states; Clear remains independent and hidden when empty. Avoid reapplying native style merely because the current title changed. Card selection and swipe dismissal unchanged.

## 0.4.62-dev

- Use host iconButton for the three icon-only floating controls, with textButton fallback if unavailable. Keep Clear on textButton; use native sizeThatFits/intrinsic width plus a content floor accounting for observed 16-point host margins. Leave native internal layout insets unchanged. Log actual button and image/label frames. Card selection, swipe dismissal and all data logic are unchanged.

## 0.4.61-dev

- Preserve host first-touch scroll lock; use the existing tap recognizer admission callback to close an expanded row when the first touch is outside it, without changing scroll permission. Remove global permission-tracing hooks.
- Native floating capsules use system symbols at 22 pt; icon-only controls are 48 pt circles, Clear is trash.fill plus count with 8 pt gap. Preserve native palette, spacing, feedback, accessibility labels and selection card geometry. Missing symbols retain text fallback.

## 0.4.60-dev

- Keep production A behavior and all selection geometry unchanged. Replace the comparison panel with explicitly armed Memory / History scroll permission tracing. Forward original setters and window touch events unmodified; log scroll permission transitions, caller stacks and touch boundaries only. Capture stops after five minutes per stage.

## 0.4.59-dev

- Remove the native checkbox, icon comparison, navigation and theme probes and their global gesture/hook installation. Keep the actual native search and swipe-delete icons, SF Symbols selection markers and passive search icon color handling.
- Floating native textButton capsules: black/white inverse theme colors, white on #FF0033 for Clear (matches YTFrameStep 0.3.35 tag fill), 48 pt layout height, 17 pt font preserving native weight, 32 pt minimum total horizontal text allowance. Keep 16 pt side/gap and 48 pt bottom, no shadows.
- Compare A both, B native vertical exit only, C collection pan exit only on the real memory list. The existing tap-close behavior is unchanged. Observe existing touch/gesture states only; no additional recognizers or scrolling intervention. Test mode is session-only and resets to A at restart.

## 0.4.58-probe

- Compare the confirmed YTIIcon image methods iconImageWithColor: and newIconImageWithColor: against SEARCH, CHECK_BOX_OUTLINE_BLANK, and CHECK_BOX. Log image existence and raster metadata; no substitute images.
- Remove standalone GOOCheckboxButton trial. Bind isolated GOOCheckboxContentView using the confirmed updateViewWithObject: API, checking contentViewClass and object identity. Compare native touch, model toggle and explicit view state update separately; log delegate and subview visual state.
- Inspect actual navigation configuration provider and header delegate classes, native navigation flags and right bar item transitions; forward original calls unchanged. No change to production search, selection or navigation UI.

## 0.4.57-probe

- Remove the unused active search icon update path and its theme observer container; retain the exact native icon/model and layout, with host color updates only.
- Developer card probe adds a separate checkbox comparison: native YTIIcon samples, standalone GOOCheckboxButton event/state observation, typed GOOCheckboxContentViewObject binding if available. No changes to real memory selection or floating buttons.
- Trace native navigation setup, configuration getter classes and right-button lifecycle separately from the theme session budget; no speculative navigation setters.

## 0.4.56-probe

- Suspend standalone search icon foreground/tint updates for the passive baseline. Keep existing icon/model and geometry, all search/selection/clear interactions and the current floating buttons. Capture actual host color writes, child image tint, navigation/title and theme state. Independent capped theme sessions.
- Inspect live navigation item/controller and button wiring, host navigation setter/lifecycle calls, selection/checkmark classes and declared signatures, and verified YTIIcon descriptor name candidates. No candidate actions or UI changes.

## 0.4.55-probe

- Retain all 0.4.54-dev behavior. Reuse the existing two-finger hold to arm a focused, 35-second theme comparison trace, sampling changed search/header color and trait state at 150 ms intervals. Record observed native page-style callback order and existing plugin icon updates, image render mode and aggregate icon raster luminance; no screenshots, search terms or title text. Export via the existing development card probe.

## 0.4.54-dev

- Enable the observed native vertical swipe exit property via a verified setter when present. Observe the existing collection pan to close still-expanded plugin rows on vertical scroll using the already tested native exit; do not replace gestures, change scroll offsets or animate the rows ourselves.
- Refresh only the standalone search icon on trait changes using the existing native foreground setter with transparent background and matching label tint. Leave host navigation title/theme behavior unchanged. Keep the tested search, selection, clearing and button layout.

## 0.4.53-dev

- Finalize button distances: 16 pt side edges, 48 pt window-bottom, 16 pt gap. Remove tuning UI, shadow comparison, disabled background experiment and extra border. Retain native capsules with no shadow. Hide Clear when no item is selected; no change to list height or other button positions.
- Tap an expanded card or elsewhere in the memory list/search area to invoke the existing native slide exit, without consuming touches or closing on the clear action itself. Close expanded rows when entering selection mode.
- Preserve the local keyword and search result during native search keyboard dismissal; submit on the keyboard Search key, keep the keyword, and distinguish explicit Clear/Cancel from end editing. Scope native search hooks to the plugin-owned search box only.

## 0.4.52-dev

- Apply the newly observed YTLightweightQTMButton light/dark disabled background setters to Clear; retain its actual disabled state. Remove the unsuccessful direct UIView background override.
- Try the verified native applyBackgroundShadow flag, with live YouTube / CALayer / Off comparison. Restore manual layer shadow properties before returning to native mode; omit the custom dark border. Keep all eight live parameters and log actual geometry, mode, flag, shadow layer and disabled color readbacks.
- Use the last tested values only as provisional defaults (38/38/14/38/38 pt, 0.10/3/0). Remove parentheses from the Clear count, separating the label and number by one space.

## 0.4.51-dev

- Trial a disabled-state background on Clear without enabling the action; prefer a signature-checked native setter, then the UIView background property on the native button.
- Long-press Select or Cancel to open a temporary live tuning panel for five window-relative edge/gap values and three CALayer shadow settings. Preserve fixed search and transparent touch-through gaps. Record requested and applied frame edges, shadow settings, mask diagnostics and available host interfaces in the export.
- Nonpersistent tuning, default geometry from 0.4.50-dev, opacity 0.15, radius 6 pt, offset Y 2 pt. Keep controls inside their container and at least 8 pt from the window bottom.

## 0.4.50-dev

- Test native YTQTMButton foreground/background styling on the existing selection buttons; use separate opaque adaptive gray pills and retain existing action colors and feedback.
- Make the surrounding container transparent and pass touches through gaps; extend the list behind it with a bottom scroll allowance. Keep the fixed native search and existing selection and removal logic. Restore the original safe-area button position without the 10 pt offset.

## 0.4.48-dev

- Return to a fixed YTSearchBoxView directly above the memory list, with no additional header or gap. Remove the variable-height header wrapper, drag target, snap animation and bottom-edge trace; do not alter scroll offsets.
- Fix the bottom toolbar downward offset at 10 pt (safely clamped if necessary), preserving the tested 52 pt bar and 44 pt native buttons. Remove the temporary input, stepper and geometry diagnostics.
- Keep the tested no-highlight selection mode, whole-card tap region, original normal-mode feedback, and local search/clear behavior.
## 0.4.47-probe

- Record bottom-edge drag displacement, content offset, insets, frame and maximum scroll position before/after the existing header/list height changes. No change to the interactive search algorithm.
- Temporary live toolbar offset field and stepper in normal mode, 0–24 pt, default 0; clamp actual downward shift to parent bounds and leave 8 pt to window bottom. Export requested/applied offset and button geometry; sample host feedback views where available. Do not persist this setting.
- In selection mode, suppress only the plugin-owned outer settings cell highlight and suspend its identified feedback gesture until selection ends or cell reuse. The full-row selection tap overlay and normal mode feedback remain intact.
## 0.4.46-dev

- Widen the selection indicator column to 56 pt; center its unchanged 24 pt symbol.
- Reduce the bottom operation bar to 52 pt, keeping 44 pt button heights and 4 pt clearance.
- Use independent native Select and Select All button instances and actions; preserve the existing selection semantics and host feedback.
- Replace binary search-header toggles with incremental vertical drag input to the verified native YTVariableHeightHeaderView height setter. Settle partial heights on release, retain the fixed fallback, and do not replace the host scroll delegate. The native controller-level coordination remains unverified.

## 0.4.45-dev

- Move the selection toolbar to the bottom safe-area edge. Retain Clear at left, Select All and Cancel at right, and normal Select at far right. Reserve extra vertical space for native button feedback.
- Attempt isolated YTVariableHeightHeaderView binding and its native height setter. Connect only the memory list's existing pan gesture to the height control; keep the verified fixed search fallback if native mount or geometry is rejected.
- Keep SF Symbols selection indicator, native icon-only swipe feedback, local search and deletion logic unchanged.

## 0.4.44-dev

- Place compact selection controls above search: blue Select / Select All / Cancel, red Clear (count). Disable Clear with zero selected. Remove the independent clear-all path; selection applies to the current results.
- Use a passive system-symbol selection indicator pending identification of the host checkbox control.
- Supply only a swipe-action icon when available; leave native alignment and action wiring intact.
- Expand the explicitly armed read-only probe for native search scroll coordination and checkbox class/state. Keep search pinned below the controls for this probe stage.

## 0.4.43-dev

- Build fix: remove the last obsolete navigation-button trial call from the settings update path. No functional changes.

## 0.4.42-dev

- Remove the experimental navigation bar buttons. Keep Mirror Memory heading.
- Expand the pinned search box to the list bounds; try endpoint-free host search icon and use a native control fallback.
- Add fixed selection controls; select visible search results or clear all local memories with confirmation. Keep native swipe deletion in normal mode. Never change the active video mirror state.

## 0.4.41-dev

- Use native YTRightNavigationButtons and descriptor-resolved icon where available; try destination preparation before appearance. Do not suppress UIKit glass.
- Name the category and management page Mirror Memory; keep the YTMirror group.
- Trial native YTSearchBoxView with a pinned sibling layout, endpoint-free model, local title/author matching and exact active section replacement. Preserve the verified single-memory removal path.

## 0.4.40-probe

- Attempt the observed YTQTMButton bar-button factory on the actual YTMirror-only visible navigation item. The button is a non-destructive diagnostic tap, and unrelated host items are never replaced.
- Export targeted search/setting/menu class and protocol signatures; inspect the actual native dialog action classes and layout style when the user explicitly samples a menu.
- Retain the validated four-line title, card and deletion code.

## 0.4.39-probe

- Merge the four-line title trial from the untested 0.4.38 draft.
- Repurpose the two-finger diagnostic gesture for explicit, bounded navigation/search/menu structure capture: controller ownership, navigation items, visible controls, targets, delegates, selectors and candidate classes. No search text, video contents or endpoint payloads are collected.
- Export accumulated header samples through the existing trial item. No guessed host navigation or search mutation; native card removal stays unchanged.

## 0.4.38-dev

- Request four title lines. The 0.4.37 probe confirmed the setter did not change the model. If direct assignment fails, respond to the two observed native title-limit getter methods only for explicitly marked YTMirror renderers.
- Keep the validated section refresh, native swipe, feedback, and cover implementation unchanged.

## 0.4.37-dev

- After verified native removeItem:, invoke reloadSectionController: once on the active native collection controller. Do not mutate local memory when the section and current list cannot be resolved.
- Set the native renderer titleMaxLineCount to five, measure preferred native row height, and log the renderer and label line limits. Preserve the validated feedback and poster layout.

## 0.4.36-dev

- Resolve the exact currently displayed settings section and matching item, call native removeItem: without duplicate collection deletion.
- Normalize the plugin-owned inner video grid touch feedback insets to zero using the verified native setter; preserve outer settings feedback and gestures.
- Keep bounded diagnostics and report source/collection counts. The trial remains after the last memory; empty-state item is rebuilt on re-entry for now.

## 0.4.35-probe

- Observe visible collection, data source, section model and controller relationships before/after the existing removal and reload.
- Observe native and outer-cell feedback, model/presentation layer geometry and available owner methods.
- No layout or deletion behavior changes; no history action invoked.

## 0.4.34-dev

- Integrate verified YTGridVideoView end-swipe model into individual native memory rows, retaining settings navigation and collection.
- Route only plugin-owned native swipe button events to local memory removal, validate row identity and record token; leave host history handlers untouched.
- Preserve the test entry for exporting bounded formal-list diagnostics.
- Multi-select/search work remains deferred. No full-swipe behavior is added.

## 0.4.33-probe

- Add a fresh endpoint-free button renderer extension to the isolated test card end-swipe model.
- Observe native swipe activation and native button creation without forcing either.
- Disable test button interaction when available; no real memory or history deletion.
- Record renderer extension presence in optional passive history comparison.

## 0.4.32-probe

- Return to the verified 0.4.29 card baseline, removing experimental slide setter hooks.
- Compare native history and plugin-owned end-swipe message schema, presence, nested message classes and controller relationships.
- Export no message values, text, identifiers, commands or tracking payloads.
- No swipe injection or memory changes.

## 0.4.29-probe

- Bind a fresh plugin-owned YTICompactVideoRenderer with title, byline, video ID and thumbnail; no navigation, menu, swipe or playback commands.
- Resolve text message type from runtime fields/descriptors and use native preferred height.
- Keep existing settings rows and their 8 pt thumbnail corners unchanged.
- Export data-model and layout diagnostics without video names or IDs.

## 0.4.28-probe

- Use native 8 pt thumbnail corner radius, restoring previous value on reuse.
- Add isolated read-only grid view trial using plugin data and existing native components only.
- Capture history entry class and candidate model classes without exporting values.
- Keep playback, storage, and existing native rows unchanged otherwise.

## 0.4.27-probe - history row UI reconnaissance

- Revert failed button-renderer trial. Maintain native layout and no normal row tap action.
- Explicit two-finger long hold arms a bounded 50-second passive UI tree sampler. Inspect native history slide gestures, accessory controls and visible menu classes during normal usage without invoking any action.
- Second hold exports class names, method signatures, frame geometry and gesture/control selector data plus native settings cell/item subclass inventory. No video metadata, visible texts or account data.
- Preserve cover cache, preferences and playback.

## 0.4.26-probe - native row overflow capability

- Disable the ordinary memory-row selection confirmation.
- Set a native button renderer using the host icon enum if available, or a native text renderer for capability verification. Do not insert or manually reparent any button.
- Bind the single already-mounted native accessory UIControl when present; open a native YouTube test action sheet. No actual removal from this test.
- Restrict text width only where a real trailing accessory is mounted; retain tested cover dimensions and image policy.
- Long-press to export local class, layout and native action diagnostics.

## 0.4.25-dev - tap to clear memory

- Native item selection opens a standard confirmation and removes only the confirmed memory, then refreshes the native settings list. Current mirror state is independent.
- Enlarge native cover to 152 x 85.5 pt for a 390 pt row, preserving native fonts and label positions relative to the cover.
- Use FrameStep source strategy: good host URL, hqdefault for low default/mq sources, original fallback; replace development maxres caches only after valid HQ download. Preserve downloaded bytes without display resampling. Use aspect fill for hqdefault to remove conventional top/bottom bands; other variants stay aspect-fit.
- Remove temporary native left-swipe probe and long-press log entry.

## 0.4.24-probe - display sampling and final native slide probe

- Preserve original cached cover; cap rendered bitmap width at 480 px with aspect preservation and high interpolation quality.
- Distinguish default disabled slide actions from active host actions, configure only a plugin-created or inactive detached native slide, and try the native attachment setter.
- Log native mounting, frame and enabled state before/after setup and on the next run loop. Restore original action block on reuse.
- No manual gesture or view reparenting, deletion, storage or player changes.

## 0.4.23-probe - native slide and cover quality

- Probe native setup and action-view factory on plugin rows with a non-destructive trash test button.
- Rank host thumbnail candidates by declared pixel area, and try high-resolution CDN variants for low-resolution sources. Preserve downloaded bytes; never replace an existing cover with a smaller image.
- Upgrade visible records with known cover sources; leave ID-only records unchanged.
- Include actual local image dimensions and native slide events in the long-press log.
- Preserve the tested row geometry and all playback/remembered-ID behavior.

## 0.4.22-dev - larger native covers

- Scope native row height and thumbnail/label geometry changes to plugin identifiers. Target 136 x 76.5 pt on a 390 pt screen; preserve aspect fit.
- Preserve native label fonts; allow up to three title lines where the native class supports UILabel.
- Keep long-press log export; record slide views both before and after an action view exists.
- No deletion behavior or playback changes.

## 0.4.21-probe - stage 2

- Request unrounded aspect-fit covers using the native thumbnail component; keep host cell layout and restore original settings on reuse.
- Inspect native slide-action classes, methods, protocols and visible view structure.
- Export local diagnostic from the temporary log button or long-press a memory row.
- No swipe deletion or other memory-management actions are connected in this probe.

## 0.4.20-dev — native cover verification

- Supply the locally saved cover bitmap through the verified YTImageView setImage:animated: interface when native settings thumbnails remain placeholders.
- Preserve all native cell dimensions, shape, text and click feedback.
- Scope the fix to stable YTMirror item identifiers and handle recycled cells.
- Keep stage 1 without search, deletion or selection in the new native list. No changes to the memory store or playback.

## 0.4.19-dev — native video list, stage 1

- Replace the intermediate mirror memory item with native YouTube settings items containing saved title, author and thumbnail information.
- Use the host thumbnail model (YTIThumbnailDetails) and saved CDN URL; no cell layout, font, or color overrides.
- Keep the existing settings category and native navigation; no secondary page in the normal path.
- Remove failed navigation redirection and the temporary probe from this branch.
- Temporarily omit search, deletion, batch selection, and more-menu from the new native list; old management page retained as a compatibility fallback if native item construction fails.
- No changes to playback logic or stored memory data. Device verification required.

## 0.4.17-dev — settings appearance

- Direct route from the native settings entry to YTMirror management when the host group is recognized; retain the previous entry as a compatibility fallback.
- Keep native navigation, with YTMirror as the page title.
- OLED-black content in dark appearance; white in light appearance.
- Fixed search field with shared 16 pt margins, 136 pt top-aligned thumbnails.
- Native icon-only swipe action and full-swipe deletion.
- No changes to mirroring, preferences, metadata or poster storage.

## 0.4.16-dev — experimental memory management

- Register a separate native YouTube Settings section and push a management page.
- Capture matched video title, author and thumbnail when remembering; no old-record backfill.
- Search by title/author; swipe, multi-select and clear all.
- Preserve the active session when clearing memory from settings.
- Store thumbnails locally; discard late results for removed records.
- Development build; native private API compatibility, navigation, appearance and metadata capture require device validation.


## 0.4.15 — Initial public release

- Horizontal mirroring for regular YouTube videos and supported Shorts.
- Per-video preference memory, independent playback sessions, and floating-player handling.
- Mirrored progress previews and live-playback exclusion.
- Repository, build script and CI packaging for public distribution; the archived functional source is unchanged.

Earlier development was private; this is the first public baseline.
