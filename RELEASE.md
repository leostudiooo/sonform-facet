# SONFORM Facet 0.4.2

Windows x64 · VST3 and standalone · [English](#english)

## 本版更新

- **琴头朝左吉他视图（默认）**：**PLAYER** 界面的电吉他默认改为**琴头朝左（Headstock Left）**布局，琴体、指板、护板、拾音器、琴桥、控制面板、变调夹及指板交互区域全面镜像适配，品位数字、徽标与控件文字保持正向可读。
- **自选朝向设置**：在 **SETTINGS → GUITAR VIEW** 新增朝向选项，支持在 **Headstock Left** 与 **Headstock Right** 之间自由切换，并随宿主工程与预设保存（加载旧工程时默认琴头朝左）。
- **掌根闷音（Palm Mute）建模优化**：
  - 闷音键位可响应 `Palm Mute` 旋钮 / MIDI CC 深度调节（未调节时默认深度 0.68，调节后映射为 `0.28–1.0`）；在 Sustain 键位后调高 `Palm Mute` 旋钮 / CC 可恢复连续宿主控制。
  - 引入随拨弦力度与各弦响应变化的动态阻尼及每音微变化（减少高速连续闷音的机械重复感），优化闷音起音瞬态并在闷音扫弦下保留力度音色动态。

## 下载与验证

安装程序可分别安装 VST3 与独立版，包含 Facet 源码和 `LICENSE.md`，发布者为 **WTdusk**。二进制文件未做 Authenticode 数字签名。

- Windows x64 Release 构建通过。
- `facet_dsp` 与 `facet_editor` 测试均通过。
- 安装程序：`SONFORM-Facet-0.4.2-Windows-x64-Setup.exe`。

---

## English

### What’s changed

- **Headstock-left guitar view (default)**: The **PLAYER** view now defaults to a **Headstock Left** layout with mirrored body, neck, pickguard, pickups, bridge, control plate, capo, and interactive hit areas while keeping labels, fret numbers, and the headstock decal upright and readable.
- **Selectable guitar orientation**: Added a **GUITAR VIEW** selector under **SETTINGS** to switch between **Headstock Left** and **Headstock Right**, saved with host projects and presets (legacy states default to Headstock Left).
- **Palm mute modeling improvements**:
  - The Palm Mute keyswitch now respects the `Palm Mute` knob / MIDI CC depth (defaulting to 0.68 when untouched, or `0.28–1.0` when dialed), and raising the knob / CC after a Sustain keyswitch restores continuous host control.
  - Added velocity- and string-dependent dynamic damping with per-pluck micro-variation to avoid machine-gunning on fast muted passages, refined muted attack transients, and preserved velocity tonal color on muted strums.

### Build and verification

The Windows x64 Release build succeeded. Both `facet_dsp` and `facet_editor` checks passed. The installer contains the Facet source and `LICENSE.md`; publisher metadata is **WTdusk**. The binaries are unsigned.
