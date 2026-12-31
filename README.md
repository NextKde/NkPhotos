# NkPhotos

NkPhotos is a local photo and video library for NextKde, with one application and
Flatpak identity: `org.nextks.photos`. It uses the shared KDE 6.11 runtime and
canonical Kos.Ui controls. Editing remains an explicit handoff of a copy to NkShot.

**Development status:** the current working tree builds locally and has synthetic
core, interface and desktop-protocol regression coverage. It remains a development
build; real desktop chooser, input-method and NkShot acceptance is still pending.
See [verification status](docs/Verification.md) for current evidence and limits.
The committed `docs/screenshots/` images show the earlier folder browser.
[中文](README.zh-CN.md)

## Library and organization

- Add a folder to reference its existing files, or import selected files as managed
  copies. Neither action moves the external originals. Folder scanning is local and
  nonrecursive. On startup without file arguments, the existing system Pictures
  directory is shown by reference. More → Startup folder lets you choose a different
  folder, restore the system default, or disable automatic opening. Missing folders
  are skipped; the entire home directory is never chosen automatically. Removing
  the startup folder also disables automatic opening. Changing this setting keeps
  previously referenced folders; remove those separately from the sidebar.
- Browse photos and videos, date groups, favorites, recent imports, hidden items,
  albums and Recently Deleted. Dates use available capture metadata with a visible
  file-date fallback; metadata support depends on the actual decoder.
- Select with Ctrl/Shift or Select All, create and rename albums, choose a cover,
  and add/remove album members. Removing an album does not delete its media.
- Search filenames, titles, descriptions, keywords and dates. Edit descriptive
  metadata in the catalog without writing to the original files.
- View images with pan, zoom and fit; play local videos with seeking and volume.
  Unsupported codecs produce a visible error rather than a playback guarantee.
- Create local Memories from selected media or a date group, choose an order and
  cover, set photo duration, and optionally select local music. Playback offers
  pause, previous/next and fullscreen. Successful scans also generate bounded
  date-based Memories once per eligible day (three or more photos, up to 12 dates
  and 200 photos each). This is not person or location recognition.

## Files, recovery and sharing

“Open files” creates a temporary viewing session. Import those files before using
persistent organization actions. Imported copies and the SQLite catalog are held
inside the application's profile; the existing folders and favorites settings are
migrated without moving external files.

Deletion moves managed copies into the application's recovery area, which is
separate from the system Trash. Referenced external files remain untouched. Recently Deleted retains items for 30 days;
expiry is processed when the application opens. Permanent removal of a reference
keeps an exclusion record so an ordinary refresh does not re-add it. Explicitly
adding its source again allows reintroduction. Recovery restores catalog state and
managed files where applicable. File operations are journaled for interruption
recovery and report individual errors.

Export originals copies the selected files to a chosen folder with collision-safe
names. Open With asks the desktop to choose another application; any sending or
sharing happens there. The app does not send messages or upload media itself.
Show in file manager requests selection through freedesktop FileManager1; if that
interface is unavailable, a notice explains that only the containing folder was
requested. Open With associates the chooser with the current Wayland/X11 window.

Edit suggests a unique name in the save dialog. Choose a new filename with
the original extension. Existing files are never replaced. The copy opens through
`nkshot --edit-existing` or its supported desktop activation interface. A failed
handoff retains the copy. Actual cross-Flatpak NkShot integration remains pending;
an Open With result also does not establish that a receiving app sent anything.

## Language and desktop behavior

More → Language offers Follow system, 简体中文 and English; changes apply on the
next launch. `--language system|zh_CN|en` overrides only that launch. System language
matching distinguishes Simplified from Traditional Chinese. Dates, numbers and file
sizes follow the system region, independently of the interface language; native
file dialogs follow the desktop language. English counts use singular/plural forms.

On NextKde, the window buttons use the optional cooperative window-controls
protocol, yielding client drawing and input only after the compositor confirms
ownership. Other desktops retain the canonical Kos.Ui client buttons. Search and
text-editing dialogs preserve input-method preedit when handling Enter/Escape.

## Controls

- Ctrl+O: open files; Ctrl+Shift+O: add a referenced folder; Ctrl+F: search.
- Double-click or Enter: view; arrows: navigate; Escape: close the active overlay
  before returning to the library.
- Ctrl/Shift-click: batch selection; Ctrl+A: select the filtered collection.
- Wheel or +/−: image zoom; drag: pan; Fit: reset the view.
- Ctrl+B: sidebar; Ctrl+I: information; F5: refresh; F11: fullscreen.
- The toolbar groups thumbnail zoom, date navigation and actions. Narrow windows
  move date navigation to a second row; thumbnail sizing remains in View options.
  Square photo thumbnails start below the toolbar and scroll underneath it.
  The toolbar fades downward from a light or dark frosted surface, with liquid
  controls above it. Keyboard navigation reveals selected photos below the toolbar.
  Sidebar icons and selected labels use the theme accent. The shared sidebar spans
  the header and navigation. When KWin blur is active its background is 90% opaque
  in light mode and 92% in dark mode. Reduced transparency, software rendering or
  unavailable blur gives a solid background. Photos stop at the divider.

## Development and review

Run the native development app locally, using the installed Qt development packages:

```sh
./scripts/dev.sh
```

The launcher incrementally builds C++ in `~/.cache/nkphotos-build`, then loads
`qml/` directly. Saving QML/JavaScript reloads the interface after a short debounce,
without recompiling or restarting the process. The library and current selection
stay alive; window geometry and the current browser/viewer page are restored.
Open dialogs, playback and other transient UI state reset. Invalid QML leaves the
previous interface open; fix the error and save again to retry. Shared Kos.Ui
components, C++ and compiled resources still require rerunning the launcher.

Development uses a separate profile in `~/.local/share/nkphotos-dev/profile` and
logs to `~/.local/state/nkphotos/dev.log` (the corresponding XDG variables are
respected). Override `NKPHOTOS_BUILD_DIR` or `NKPHOTOS_DEV_PROFILE` when needed.
No Flatpak packaging or installation is required. Native manual builds remain:

```sh
cmake -S . -B build -G Ninja -DNKPHOTOS_BUILD_TESTS=OFF
cmake --build build
./build/nkphotos --qml-dir "$PWD/qml" --profile "$HOME/.local/share/nkphotos-dev/profile"
```

Close the running development app before relaunching after a C++ change; repeated
launches otherwise activate the existing instance.

Required Qt modules include SQL (with QSQLITE), Multimedia and LinguistTools.
KF6WindowSystem 6.0+ provides the supported Wayland parent-window export used by
Open With. The KDE 6.11 runtime provides the Qt modules and FFmpeg/ffprobe used for
bounded video metadata/poster extraction; the updated dependency still needs
packaged validation. No private Qt runtime, WebEngine, network permission or host background
indexer is added. See [packaging](packaging/flatpak/README.md) and
[architecture](docs/Architecture.md).

The explicit `--screenshot=/absolute/new-file.png` option captures the app's Qt
scene and exits. It requires `--profile=/absolute/disposable-profile`; use synthetic
media locally or in the authorized VM. Compositor-drawn window buttons can be absent
from this image; verify those with a bounded screen-area capture. For automated
D-Bus tests, use `tests/session-bus.conf` to disable desktop service activation;
plain `dbus-run-session` alone does not provide that isolation. `--screenshot-view` chooses
a real application view (for example `gallery`, `info`, `albums`, `months` or
`selection`); views requiring media fail if no matching media exists. These images
are for human review, not automated assertions. `--appearance=light|dark` and
`--window-size=1080x720` select presentation. Do not use a personal library profile.

Image pan/zoom is adapted from KDE Koko. See [NOTICE](NOTICE.md) for attribution.
Apple's [Photos guide](https://support.apple.com/zh-cn/guide/photos/welcome/mac)
informs the local workflow; iCloud, shared cloud libraries, person recognition and
an internal adjustment editor are outside this iteration.
