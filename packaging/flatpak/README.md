# Flatpak / 打包

One app: `org.nextks.photos`, executable `nkphotos`. Shared runtime:
`org.kde.Platform//6.11`; build SDK: `org.kde.Sdk//6.11`. No BaseApp or
private Qt. The optional NextKde window slot is built from the pinned
`shell/native/surface-shape` source at `d7b34a8e8b37a9fb7605333f10d02f7b16e70743`.
It is loaded from the app to negotiate cooperative window controls. The sidebar
uses the advertised Wayland blur protocol without extra D-Bus access.
Kos.Ui is statically linked. Qt and
image plugins are supplied by the runtime. SQL/QSQLITE, Qt Multimedia and the
FFmpeg/ffprobe tools are also supplied by KDE 6.11. Audio output uses the narrowly
scoped PulseAudio socket; no network access is granted. Build only in the designated VM.

窗口控件使用随包构建的可选平台模块，失去接管时恢复客户端按钮。侧栏通过 Wayland 检测模糊能力，无需新增沙箱权限。
本次图库扩展增加 SQL 和多媒体模块，复用同一 KDE runtime，不增加独立 Qt 环境。
视频元数据及封面使用 runtime 已有工具；播放格式依赖 runtime 编解码器支持。
本分支尚未重新构建开发包，下面的体积及启动记录属于历史版本。

```sh
flatpak-builder --user --force-clean --repo=tmp/repo tmp/flatpak-build packaging/flatpak/org.nextks.photos.json
flatpak build-bundle tmp/repo tmp/org.nextks.photos.flatpak org.nextks.photos
flatpak install --user tmp/org.nextks.photos.flatpak
flatpak run org.nextks.photos
```

The first development bundle was built, installed and launched in VM 172.20.23.3.
It is approximately 1.1 MB compressed / 5 MB installed, excluding the shared
runtime. Exact checks and remaining release gates: [verification](../../docs/Verification.md).

文件夹及图片通过门户选择，不授予全盘或主目录访问、不授予网络访问。
明确点击“编辑”后，通过保存对话框只将新副本的独立文档授权给 `org.nextkde.nkshot`，
再通过其 KDBusService `CommandLine` 调用 `--edit-existing`。只允许此固定编辑器；
不运行 flatpak-spawn，不增加宿主辅助服务。

File/folder portals authorize browsing. SaveFile requests an individual
document for the editing copy. NkPhotos reuses that document ID and never
delegates the directory grant. Ordinary paths use a persistent export. Only that copy is granted
read/write access to the fixed NkShot identity. Missing editor and failed exports
are visible. No automatic MIME/default-app changes or catalog publication.

The NkShot checkout examined still has a legacy upstream Flatpak manifest. Its
actual released ID, D-Bus activation and document permissions must be verified
with a real `org.nextkde.nkshot` bundle before claiming cross-Flatpak integration.
No working NkShot is silently replaced with Spectacle.

## Candidate checks / 候选验收

The read-only workflow runs the gallery, control and private D-Bus suites. On
separate native x86_64 and aarch64 runners it builds the pinned app and sources,
opens the final bundles, installs the app, captures the synthetic gallery under
Xvfb, uninstalls it, reinstalls the same bytes and opens the viewer. Each archive
includes a single-architecture schema 2 plan and SHA256SUMS. These are test
inputs only. Merge the two entries only after their version, revision and
application ID match and the remaining [release gates](../../docs/Verification.md)
are satisfied. This workflow has no publishing permission.

只读工作流使用独立临时目录和合成图片。每个架构各自编译、安装、卸载、重装并启动。
客户端回退截图和私有总线的编辑器缺失测试不代表真实桌面接管或跨沙箱编辑验收。
首次正式发布和市场提交仍需通过验证文档列出的项目。
