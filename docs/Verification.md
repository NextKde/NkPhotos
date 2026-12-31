# Verification / 验证

## Current local verification / 当前本机验证

2026-11-13: the working tree based on `f88db5e` (committed 2026-12-04 as `872c6eb`) builds on the authorized
maintainer workstation with Qt 6.12.0, GCC 16.2.1 and KF6WindowSystem 6.31.0.
This supersedes the earlier uncompiled checkpoint and blocked VM transfer; it is
not a packaged release or approval of every visual/product detail.

当前工作树已完成本机原生构建及合成素材回归；旧的“尚未编译”记录已被本节取代。
所有测试使用一次性 profile，不扫描个人图库。本轮没有制作、安装或发布 Flatpak，
下面的 VM 包与截图仍仅代表历史版本。

### Automated results / 自动回归结果

- CTest: **3/3 targets passed**. `photos`: **14 passed / 0 failed**;
  `photos_ui`: **11 passed / 0 failed**; `photos_desktop`: **8 passed / 0 failed**.
  Counts include QtTest initialization/cleanup; the UI target contains eight
  English/Chinese × light/dark × normal/740×480 rows and a protocol adapter case.
- Core coverage includes language persistence and launch-only overrides, Simplified
  versus Traditional Chinese matching, English plural forms, unchanged regional
  locale, ISO date keys, localized file sizes, automatic memory date labels without
  rewriting custom names, translated operation status and synthetic export.
  The folder/favorites test now waits for asynchronous work, isolates its SQLite
  database, and verifies favorite recovery after explicitly re-adding the source.
- UI checks measure icon/text centers against sidebar backgrounds, toolbar bounds
  at 740–1440px, initial/scrolling photo placement, and native ownership/fallback
  without losing control layout. They exercise language preferences, menus, zoom,
  keyboard navigation, missing files, date/album/memory pages, and preedit Enter/Escape
  in search, collection naming, memory naming and the information panel. No QML
  warnings were emitted by the passing runs.
- Reduced transparency and solid material mode use an opaque sidebar; the complete
  CTest UI suite also runs with software rendering. These checks establish fallback
  behavior, not pixel-identical GPU/software effects.
- Desktop mocks verify literal Unicode/space/percent/hash/newline file names,
  FileManager1 selection and directory fallback, inaccessible files, read-only portal
  descriptors, accept/cancel/failure, and responses sent before OpenFile returns.
  The same suite passed on actual Wayland with nonempty exported parent handles.
  It does not establish a real chooser selection or a successful receiving app.

### Native visuals and scaling / 原生视觉与缩放

- The actual app was launched through `scripts/dev.sh` with synthetic photos and a
  disposable profile. KWin reported the control surface declared, active and painted,
  with a 70×14 logical-pixel union and three 14px circles spaced 28px apart.
- A ScreenShot2.CaptureArea capture limited to the **80×24 logical-pixel button region**
  confirmed that the compositor's three controls are visible. It produced a 160×48
  image on the 2× display. Both Qt `grabWindow()` and Spectacle's active-window capture
  omitted those effect pixels on this session; those images alone cannot verify
  compositor controls. No whole-desktop screenshot was used.
- Wayland UI rows (Chinese compact and English dark) passed at measured effective
  scales **1×, 1.5× and 2×**: a 740×480 window produced 740×480, 1110×720 and 1480×960
  images. The host display is 2×, so the first two use QT_SCALE_FACTOR=0.5/0.75.
  With those overrides the protocol declined ownership and canonical client buttons
  remained visible; with the native 2× scale ownership was active. This is layout
  and fallback coverage, not acceptance of real multi-monitor scaling.
- Screenshots were inspected for selected sidebar alignment, frosted-header scrolling,
  dates, memories, information and solid fallback. The date-card action now has white
  ink over its shaded image; long daily labels have three lines and a smaller font.
- Bright, dark and checkerboard photo fixtures passed the final Wayland Chinese compact
  and English dark rows: **4 passed / 0 failed**, including initialization/cleanup.
  Native control ownership remained active. Scrolling and fallback screenshots in
  `/tmp/nkphotos-final-contrast/` were inspected; this does not imply final user approval
  of the visual design. Further verification was stopped at the user's request.

The first expanded UI run stopped because its test stayed in a newly created empty
album before reopening a photo. The test now navigates back through the real All
Photos action. The successful complete run above includes that correction.

### Reproduction and local evidence / 复验与本地产物

```sh
cmake -S . -B ~/.cache/nkphotos-build -G Ninja -DNKPHOTOS_BUILD_TESTS=ON
cmake --build ~/.cache/nkphotos-build --target nkphotos photos_tests photos_ui_tests photos_desktop_tests --parallel 2
ctest --test-dir ~/.cache/nkphotos-build --output-on-failure

NKPHOTOS_PRIVATE_TEST_BUS=1 QT_QPA_PLATFORM=wayland dbus-run-session \
  --config-file="$PWD/tests/session-bus.conf" -- ~/.cache/nkphotos-build/photos_desktop_tests
QT_QPA_PLATFORM=wayland NKPHOTOS_REQUIRE_NATIVE_CONTROLS=1 \
  NKPHOTOS_ARTIFACT_DIR=/tmp/nkphotos-review ~/.cache/nkphotos-build/photos_ui_tests \
  galleryViewerAndKeyboard:chinese-compact galleryViewerAndKeyboard:english-dark
```

Use the custom bus configuration: a plain `dbus-run-session` can still activate
system-installed portal/file-manager services. An earlier test exposed that behavior;
the final configuration has no service directories. It prevents missing-service
cases from launching desktop applications. Stopping two processes from that earlier
attempt was denied by automatic approval; no alternate cleanup was attempted.

Local, disposable evidence (not committed artifacts):

- `~/.cache/nkphotos-build/Testing/Temporary/LastTest.log`: complete passing CTest run.
- `/tmp/nkphotos-final-software/`, `/tmp/nkphotos-final-scale1/`,
  `/tmp/nkphotos-final-scale1.5/`, `/tmp/nkphotos-final-scale2/`: UI scenes and fallbacks.
- `/tmp/nkphotos-final-native/`: date-card readability refinements.
- `/tmp/nkphotos-visual-check-9uybxlnu/controls.png`, `window-controls.json`,
  `controls-meta.json`: actual bounded compositor pixels, ownership and capture scale.

Qt emits QML build-tool path warnings and notices about optional installed plugins
without local build targets. KF6 marks the pre-6.28 export API deprecated; it remains
in use for compatibility with the declared KF6 6.0 minimum. None failed the build.

### Remaining acceptance / 仍待验收

- Actual desktop file/folder pickers and Open With: accept/cancel, focus/parenting,
  remembered/revoked portal grants; real FileManager1 selection in Dolphin or another
  manager; real Fcitx5/IBus candidate-window interaction. Synthetic preedit events
  and private-bus mocks do not replace these checks.
- Real NkShot copy opening, saving and refresh, including sandbox grants; native
  window-button click/hover/maximize/minimize and real multi-monitor transitions.
- Import/recovery interruptions, batch cancellation, removable/read-only sources,
  representative video codecs and memory playback with local music remain broader
  library acceptance work; the counts above do not certify every expanded workflow.
- Packaged dependency validation for KF6WindowSystem on org.kde.Platform//6.11.
  No new FileManager1 sandbox permission has been added.
- Test the first scan of 800 synthetic images on a slow portal mount without F5.
  Verify progress past ten seconds, responsive navigation and all 800 unique rows.
  Revoke the directory, refresh, relink it and check that the warning clears.
  In one session cancel SaveFile on a PNG (no copy or grant), accept the default
  for a different JPEG and reopen the PNG. Each suggestion must match the
  source and extension and use a fresh name. For the accepted JPEG,
  compare the copy and original hashes and inodes, and check the editor only
  receives read/write on that file. See [index limits](Architecture.md).

  在慢速门户目录一次加入 800 张合成图片，期间切换侧栏，核对完整计数和撤权重授权。
  同进程先取消 PNG 编辑，再接受 JPEG 默认名，再次编辑 PNG，核对每次名称和扩展名。
  验证取消不写文件、确认后原图和副本哈希相同且 inode 不同、编辑器仅获副本读写权限。
- Indexing remains nonrecursive.
  Recovery/expiry handles at most 100 operations/items at startup; there is no
  periodic cleanup. The earlier hourly-deletion change was denied and remains unapplied.

真实输入法、桌面选择器/文件管理器、NkShot 以及打包后的权限与依赖仍待联调。
核心、界面和协议回归通过不等于这些项目已完成，也不等于用户已认可最终视觉。

## Historical baseline / 历史基线

2026-11-11: first development build verified on VM **172.20.23.3**.
Code revision: `4653408`. The maintainer host was used only for source/Git and
viewing screenshots captured in the VM. No host builds, tests or application runs.

## Passed / 已通过

- Native CMake/Ninja Debug build with Qt 6.10.2 on Ubuntu 26.04.
- CTest: both targets passed. Nine core regression cases cover literal Unicode,
  spaces, percent/hash/newline paths, non-recursive enumeration, symlink skipping,
  canceled/stale scans, corrupt/changed files, decoder/file-size bounds, registered
  image access, favorites persistence, removing folder references without file
  deletion, automatic refresh after external changes, and non-overwriting copies.
- Three UI cases: English light, Chinese dark, Chinese 740×480. They load the real
  QML module, exercise gallery/viewer, keyboard navigation, zoom/fit, information,
  missing selection and return-to-gallery on folder opening. No QML warnings.
  Offscreen/software CTest passed; Wayland desktop UI cases also passed. The
  last folder-opening regression was rerun in the offscreen suite.
- Actual native executable: Wayland startup, Unicode filename, Chinese language,
  and second-process forwarding to the existing profile/window.
- Release Flatpak built against `org.kde.Sdk//6.11`, bundled and installed in
  the VM. Installed runtime is **org.kde.Platform/x86_64/6.11**, reusing the VM's
  existing platform. No extra app runtime or BaseApp.
- Installed Flatpak smoke: Wayland launch, `--file-forwarding` with a Unicode
  image, second-process activation, and denial of the original ungranted host
  pathname. Startup emitted no errors. This smoke does not replace interactive
  file-picker acceptance.
- Desktop entry and AppStream metadata validation passed (AppStream: one
  pedantic suggestion). No public release or MIME-default changes performed.

虚拟机已通过源码构建、数据与界面回归、Wayland 启动、重复打开转交已有窗口，
以及实际 Flatpak 打包、安装和启动测试。界面截图由虚拟机生成，图片均为测试素材：
[照片库](screenshots/gallery.png)、[看图](screenshots/viewer.png)。

## Build artifact / 开发包

- VM: `/home/amao/NkPhotos/tmp/org.nextks.photos.flatpak`
- Bundle: **1,097,864 bytes** (~1.1 MB); installed application: **5,004,800 bytes**
  (~5 MB), excluding shared runtime and optional debug symbols.
- Bundle SHA-256: `a5a04ba605af20f517ad355e73031fcb57145ada5142bd345cb5835870520c9b`.
- Platform commit: `fb23e178d082b117df7924f9a84710992ec233ebc007385feb85d349c4c81415`.
- Logs in VM: `NkPhotos-build.log`, `NkPhotos/build/Testing/Temporary/LastTest.log`,
  `NkPhotos/tmp/wayland-ui.log`, `NkPhotos/tmp/flatpak-build.log`.

The SDK, flatpak-builder and AppStream compose tools were added only to the VM's
build environment. The application manifest builds one module. Runtime-inherited
KDE settings access includes read-only `xdg-config/kdeglobals`; no home-directory,
whole-filesystem or network permission was added.

## Still pending before release / 发布前待验收

- Interactive real desktop file/folder picker: accept/cancel, remembered portal
  grants after restart and revocation, destination folder write access.
- A real **org.nextkde.nkshot** Flatpak: D-Bus activation, copy grants, opening,
  saving and returning to the refreshed image. NkShot was not installed in this VM;
  the inspected upstream manifest still uses Spectacle's old identity. Creating
  a copy is tested; successful editor handoff is **not** claimed.
- Actual touch/pinch/pan gestures and larger real photo collections. Tests do not
  establish a performance guarantee for every codec or hostile image.

真实文件选择器交互、权限撤销后重选和 NkShot 跨沙箱编辑尚待联调。
当前交付的是可安装的开发版；这些项目未完成前不作为正式发布验收通过。
