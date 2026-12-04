# 界面收尾与后续待办

更新：2026-12-04。当前功能已提交为 `872c6eb`（基线 `f88db5e`），不是发布版本。

## 已确定的设计约束

- 首屏照片从顶部工具栏下方开始；只有滚动后才进入面板下方并透出颜色。
- 图库和相簿内部的照片缩略图使用直角；日期、相簿和回忆封面保留卡片圆角。
- 顶部磨砂背景随深浅主题变化并向下渐淡；液态玻璃控件独立于遮罩。
- 左上“照片”标题保持 22px Bold、左距 14px。窗口按钮保持当前布局，通过 NextKde 协议交给合成器绘制与处理输入。
- 使用 pinned canonical Kos.Ui，不复制修改共享控件。本机 `scripts/dev.sh` 开发与热重载，不制作 Flatpak。
- 界面修改主动检查几何、字体、颜色、边距、真实交互和截图，不能用编译通过代替视觉检查。
- 本土化同时包含多语言、地区格式和 Linux 桌面行为；macOS Photos 只是视觉参考。

## 已落地并验证

- [x] 首屏顶部占位、滚动透色及键盘选中项避让工具栏；直角照片缩略图与边框。
- [x] 主题磨砂渐淡层、操作组图标颜色、移除标题额外胶囊；文件夹背景宽度、紧凑侧栏留白与 36px 底栏。
- [x] 修正侧栏激活行垂直居中：消除继承的上下大 padding，按内容高度设置对称边距。测试测量图标/文字中心相对背景误差小于 0.51 逻辑像素，并查看实际截图。
- [x] 可选 NextKde WindowControlSlot 适配：发布真实 action/坐标，只有接管确认后才隐藏禁用客户端按钮；撤销或缺失协议恢复 canonical 控件。mock 覆盖动作数量、顺序和布局占位。
- [x] 真实 Wayland 下确认协议 active 和 KWin painted；限定按钮区域的屏幕截图确认合成器绘制的三个按钮可见。Qt 场景截图和本机 Spectacle 窗口截图均可能漏掉这层。
- [x] 中英文 × 深浅色 × 普通/740×480 共八场景；740–1440px 工具栏断点、侧栏折叠、菜单、缩放、键盘返回、日期/相簿/回忆页面与空相簿。
- [x] 减少透明度、solid 模式与软件渲染下的侧栏实色回退。
- [x] 有效 1×、1.5×、2× 的布局/滚动截图与交互回归。当前屏幕原生 2×；Qt 参数模拟较低倍率时协议拒绝接管，客户端按钮回退有效。真实多屏切换仍待验收。
- [x] 日期卡片加号改为白色；长日级日期缩小字号、允许三行，并检查未被截断。
- [x] 修正核心收藏测试的来源语义、异步等待和每用例数据库隔离，验证移除来源不删除原件、重新添加后恢复收藏。
- [x] 更新中英文 README、架构和验证文档，替换旧“尚未编译”状态并单独保留历史 VM 记录。

## 多语言与 Linux 适配 P0

- [x] “更多 → 语言”提供跟随系统／简体中文／English，持久化并说明下次启动生效；启动参数仅临时覆盖，不把繁体中文当简体中文。
- [x] 加载 Qt base/declarative 中文翻译及应用翻译；359 条中文译文、12 条英文复数消息。CMake 单独维护英文 plural catalog。
- [x] 数量复数和数字格式、日期分组、自动日期回忆标题、文件大小与操作结果本地化；界面语言与系统地区分开，ISO 日期键和用户自定义标题不被改写。
- [x] “在文件管理器中显示”使用 FileManager1.ShowItems，保持字面路径；不可用时打开所在目录并明确提示没有选中文件，不硬编码 Dolphin。
- [x] Open With 增加 Wayland 父窗口导出及 X11 窗口 ID，结束时释放；只读 FD、提前订阅结果、超时和取消有测试。新增 KF6WindowSystem 依赖理由已记入架构文档。
- [x] 搜索、集合命名、回忆命名、信息面板在预编辑期间保护 Enter/Escape；合成输入法事件测试通过。
- [x] 文案明确应用“最近删除”恢复区与系统回收站分开；保留外部原件，不改变已有删除语义。
- [ ] 真实 KDE 文件/目录选择器与 Open With 的选择、取消、窗口归属和焦点；真实文件管理器选中目标及权限撤销后的行为。private-bus mocks 不算这项完成。
- [ ] 真实 Fcitx5/IBus 候选窗、中文输入和焦点切换；合成 preedit 不等同此项验收。

## 仍需视觉与平台验收

- [x] 明亮、昏暗、棋盘纹理合成素材的滚动回归与截图检查：真实 Wayland 中文紧凑／英文深色场景通过，协议接管保持 active。截图位于 `/tmp/nkphotos-final-contrast/`；当前设计不代表用户已认可最终效果。
- [ ] 原生窗口按钮的点击、hover、最大化/最小化，以及真实多屏/缩放转换；已完成协议和绘制像素验证，不能据此宣称全部行为通过。
- [ ] 系统主题、强调色、字体、无障碍偏好与弹窗定位。
- [ ] 空图库/异常提示、更多日期与长标题状态；软件渲染不承诺与 GPU 的卡片圆角/材质逐像素一致。
- [ ] Dolphin 拖入、外部重命名/移动、U 盘断开重连、权限不足和只读目录。
- [ ] 真实 NkShot 副本打开、保存回传及跨沙箱授权；不将 Open With 返回成功称为分享成功。
- [ ] .desktop MIME 与实际编解码器、单实例转交的新版桌面复验；不自动抢占默认应用。
- [ ] KF6WindowSystem 在既有 org.kde.Platform//6.11 下的打包依赖验证。本轮未扩大沙箱 FileManager1 权限。
- [ ] 其他语言扩展时再验长文本、复数规则、RTL 与字体回退；当前支持范围为 English/简体中文。

## 验证入口与证据

```sh
cmake -S . -B ~/.cache/nkphotos-build -G Ninja -DNKPHOTOS_BUILD_TESTS=ON
cmake --build ~/.cache/nkphotos-build --target nkphotos photos_tests photos_ui_tests photos_desktop_tests --parallel 2
ctest --test-dir ~/.cache/nkphotos-build --output-on-failure
QT_QPA_PLATFORM=wayland NKPHOTOS_REQUIRE_NATIVE_CONTROLS=1 NKPHOTOS_ARTIFACT_DIR=/tmp/nkphotos-review ~/.cache/nkphotos-build/photos_ui_tests galleryViewerAndKeyboard:chinese-compact galleryViewerAndKeyboard:english-dark
./scripts/dev.sh
```

- 完整 CTest：3/3 targets 通过；核心 14、UI 11、桌面协议 8 个 QtTest 结果均无失败（包含初始化/清理）。日期卡片最后调整另跑真实 Wayland 中/英文与软件渲染紧凑场景通过。
- 桌面测试必须用 `tests/session-bus.conf`，禁止自动激活真实 portal/file-manager；普通 `dbus-run-session` 仍可能启动系统服务。
- 当前截图目录：`/tmp/nkphotos-final-software/`、`/tmp/nkphotos-final-scale1/`、`/tmp/nkphotos-final-scale1.5/`、`/tmp/nkphotos-final-scale2/`、`/tmp/nkphotos-final-native/`。
- 合成器按钮像素及诊断：`/tmp/nkphotos-visual-check-9uybxlnu/controls.png`、`window-controls.json`、`controls-meta.json`。仅捕获该合成应用的按钮区域。
- 临时产物会随系统清理消失；完整范围与局限见 [Verification.md](Verification.md)。
- 不使用个人图库自动截图。C++/资源改动后需关闭旧开发进程再运行脚本；QML 保存后热重载。
