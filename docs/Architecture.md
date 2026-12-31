# Architecture / 架构

NkPhotos remains one standalone Qt Quick application and one Flatpak identity,
`org.nextks.photos`. Kos.Ui supplies the shared controls, the adapted Koko ZoomArea
supplies image navigation, and NkShot owns editing. The library expansion replaces
transient folder-only organization with a persistent SQLite catalog.

一个独立应用提供图库、看图、视频和回忆播放；共享 Kos.Ui 控件与 Koko 缩放组件。
编辑仍交给 NkShot。本次将文件夹浏览模型扩展为持久化 SQLite 图库。

## Catalog and identity / 图库和身份

`LibraryStore` opens a worker-thread-owned QSQLITE connection. Its versioned schema
records media, source folders, source membership, albums, Memories, ownership and
file-operation journals. The legacy QSettings folders/favorites migrate in a
transaction, retaining unavailable and favorite-only references. Existing settings
are not erased. Media UUIDs are independent of paths and thumbnail revision tokens.

`PhotoLibrary` is the QML-facing model. It serializes work and publishes snapshots;
collection queries must not erase persistent records absent from their result.
Viewing focus, batch selection and operation snapshots are separate. Batch actions
receive captured IDs, so a later change of selection cannot retarget a pending
folder picker or confirmation. Hidden/deleted media is excluded from ordinary
collections and playback. External disappearance is an availability state.

SQLite 连接只属于工作线程；媒体 ID 不随路径或缩略图版本变化。浏览集合不删除其他集合
记录；查看焦点、多选和批量操作目标分离。隐藏和已删除内容不进入普通浏览/播放，
外部文件失联只标记不可访问。

## Reference, import and recovery / 引用、导入和恢复

Adding a folder records a nonrecursive source reference. Opening individual files
creates a temporary session. Import explicitly copies selected files to managed
storage. The data root sits next to the profile settings, including the database,
originals and recovery directory; `--profile` therefore isolates all library data.

Managed copies have recorded ownership. Trash/restore/purge and import/export use
journal records and unique destinations. Recovery does not adopt arbitrary files
that happen to occupy an operation destination. Permanent deletion is restricted
to verified managed files; external originals are never deleted. References keep
tombstones after permanent removal so refresh cannot resurrect them. Explicit
source re-addition can reintroduce references. Recovery/expiry processes at most
100 operations/items at startup; there is no periodic cleanup or background service.
The application's recovery area is separate from the freedesktop system Trash.

添加文件夹仅记录位置；打开文件仅临时查看；导入明确创建副本。数据库、托管原件、恢复区
都随 profile 隔离。永久删除只处理有归属记录的托管文件；引用保留排除记录，刷新不复活。
文件事务保留中断日志；启动时有界处理最多 100 条恢复/到期记录，不做定时清理。
应用恢复区与系统回收站分开。

## Media and resource bounds / 媒体与资源边界

Still images use `ImageProvider`, asynchronous scaled reads and a 48 MiB thumbnail
LRU. Preview bounds remain 4096 px, 64 MiB source files, dimensions at most 40,000 px
and 120 megapixels; decoders without scaled reading are limited to 32 megapixels.
Qt's per-read image allocation limit is 128 MiB. These image-preview limits do not
apply as a promise about video codec cost.

Qt Multimedia provides video and local music playback. Runtime `ffprobe` reads
bounded video metadata on the serialized worker. `ffmpeg` generates a first-frame
poster with bounded concurrency, output and elapsed time; no network URI is used.
Dates use plugin-readable capture metadata when available and a labeled file-date
fallback otherwise. This iteration does not add a dedicated EXIF library or person
recognition. Supported codecs depend on the deployed runtime/extensions. The serial worker keeps a
nonrecursive iterator open across SQLite batches of up to 128 media items or
about 1.5 seconds of inspection. It reports committed counts and yields to
explicit changes via cancellation and a fresh pass. The discovery limits per
refresh are 64 sources, 20,000 media items, 100,000 file candidates and three
minutes, checked between files. Final availability checks use each known path.
A partial scan never implies deletion. Temporary file opens retain their own
ten-second limit.

来源索引在后台延续同一非递归迭代器，每 128 项或约 1.5 秒提交一批并更新计数。
用户修改优先，随后自动重扫。每轮最多 64 个来源、2 万项媒体、10 万个候选文件，
在文件之间检查三分钟预算。中断不会推断文件已删除。临时打开文件仍有单独的十秒预算。

图片保留有界异步解码和缓存；视频/本地音乐使用 Qt Multimedia，信息与封面使用 runtime
已有工具。拍摄日期不可读取时明确回退文件日期，不虚构 EXIF 或人物识别能力。

## Desktop integration / 桌面交接

Edit suggests a fresh name in SaveFile. A portal destination must be a single
document directly under its ID. Reuse this ID because re-adding a FUSE child
descriptor can fail after dentry invalidation. Refuse nested paths so a directory
ID can never reach GrantPermissions. Plain files use Documents.Add with a
read/write descriptor for the copy. Only NkShot gets read/write access to the
new file. A failed dispatch leaves the saved copy available.

编辑通过保存对话框申请单文件授权。只复用独立副本的文档 ID，拒绝以目录 ID 授权。
普通路径用副本的读写描述符导出。仅向 NkShot 授予副本的读写权限。
`ShareBridge` requests the desktop's OpenFile chooser with a read-only descriptor,
explicit application selection and asynchronous response/error handling. It subscribes
to the request before dispatch to handle an early portal response. KF6WindowSystem
(6.0+) is the additional dependency: `KWaylandExtras` exports the parent Wayland
window using the supported KDE API; X11 uses its window ID. Export and method calls
are bounded, and the parent handle is released on completion, cancellation or teardown.
The compatibility API also works with KF6 versions before 6.28, where its replacement
was introduced. This adds a library dependency, not a service or private Qt runtime.

Show in file manager calls freedesktop FileManager1.ShowItems with fully encoded
literal file URLs. A missing interface falls back to opening the containing directory,
with a notice that selection was not performed. No file-manager executable is assumed.
The Flatpak manifest has not gained FileManager1 permission; sandbox deployments may
use the fallback and still require packaged verification.

编辑先存副本并授权交接；启动成功不等于保存完成。打开方式只交给用户所选应用，
不自动发送内容。新增 KF6WindowSystem 用于 Wayland 父窗口导出，X11 使用窗口 ID；
请求结束即释放导出。文件管理器交接保持字面路径，回退时明确说明没有选中文件。
未扩大 Flatpak 权限；实际 NkShot/portal 联调状态见验证文档。

## Language and window controls / 语言和窗口按钮

`LanguageSettings` persists system / zh_CN / en, applied on the next launch.
An explicit `--language` override affects that process only. Simplified Chinese
loads Qt base/declarative and application catalogs; English has a plural-only
catalog managed by CMake's PLURALS_TS_FILE. Traditional Chinese is not silently
mapped to Simplified Chinese. No call changes the default QLocale: dates, numbers
and file sizes follow the system region, while native desktop dialogs follow the
desktop language. Date filtering retains ISO keys. Automatic Memories use the
existing generation marker to format untouched date names; custom names remain literal.

The pinned `KosWindowControlsHost` owns the shared controls and their optional adapter.
It loads the optional Kos.SurfaceShape WindowControlSlot dynamically and publishes
the actual action rectangles. Client buttons retain layout space and yield drawing
and input only after `active` confirms compositor ownership. Unavailable/revoked
protocol support restores the canonical client buttons. This requires neither
application-specific KWin rules nor background sampling.

语言偏好下次启动生效，临时启动参数不覆盖偏好；系统地区独立控制日期、数字、大小格式。
自动回忆仅格式化未改名的日期标题，自定义标题原样保留。窗口按钮通过公共可选适配器
接入 NextKde 协议，收到接管确认才交出绘制与输入，协议不可用时回退 canonical 控件。
搜索、集合命名、信息和回忆编辑在输入法预编辑期间保留 Enter/Escape 的输入法处理。

## Packaging and screenshots / 打包与截图

The app reuses `org.kde.Platform//6.11`. SQL and Multimedia are runtime modules;
audio playback adds the PulseAudio socket permission. There is no new private Qt,
WebEngine, broad filesystem/network permission or resident host service.

`ScreenshotCapture` is enabled only by an explicit command-line option and requires
a separate profile plus a new absolute output path. It navigates the real loaded
window, waits for visible image loading, captures that application window and exits.
It supplies an artifact for human review, not a test harness or acceptance claim.
`grabWindow()` captures Qt content; compositor buttons require a separate bounded
screen-area capture. On the tested KWin session, Spectacle's active-window capture
also omitted these effect pixels. Protocol ownership and paint diagnostics were
checked alongside a ScreenShot2.CaptureArea image restricted to the synthetic
window's control region.

Desktop protocol tests run under a private bus configured by `tests/session-bus.conf`,
which has no service directories. Missing-service tests cannot activate the real
portal or file manager. Tests use temporary profiles and synthetic media throughout.

共用 KDE runtime，仅增加播放音频所需权限。截图开关抓取应用 Qt 内容，要求独立配置和
新的绝对输出路径；合成器按钮另查协议状态与限定区域屏幕像素。桌面协议测试总线禁用
真实服务自动启动，全程使用一次性配置与合成素材。
