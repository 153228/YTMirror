# YTMirror

[简体中文](#简体中文) · [English](#english)

## 简体中文

YTMirror 是一款适用于 iOS YouTube 的水平镜像插件，最初旨在辅助羽毛球等运动的动作观察与技术学习。用户也可扩展至其他需要改用惯用视角观看视频的场景。

插件仅对视频画面进行水平翻转，不改变播放器界面及其他内容，并尽可能保留 YouTube 原有的界面、交互方式和播放体验。

本项目由我与 [ChatGPT](https://chatgpt.com/) 6.2 Sol 模型共同开发。我负责提出功能需求、设计交互、验证方案的可行性、进行实际设备测试，以及决定采用何种技术方案；ChatGPT 负责技术分析、方案探索、代码编写、问题排查及代码优化。双方通过持续讨论、对照试验与迭代测试共同完成本项目。

### 主要功能

#### 视频镜像

- 支持普通视频及 Shorts 的水平镜像。
- 在播放器控制区域提供镜像按钮。
- 仅翻转视频画面，不影响播放器界面及其他操作。
- 镜像状态下同步翻转进度条预览画面。
- 普通视频、Shorts 及悬浮播放器的播放会话状态独立管理。

#### 镜像记忆

- 单击镜像按钮切换当前视频的镜像状态。
- 长按镜像按钮保存或清除当前视频的镜像记忆。
- 再次打开已保存镜像记忆的视频时，自动应用镜像偏好。
- 镜像记忆与当前播放会话的镜像状态独立管理。

#### 镜像记忆管理

- 在 YouTube 设置中提供 Mirror Memory 入口。
- 通过视频封面、标题和作者识别已保存镜像记忆的视频。
- 按镜像记忆的添加时间倒序排列。
- 支持通过视频标题及作者搜索。
- 支持左滑清除单条记忆、多选清除及全部清除。
- 支持镜像记忆总数统计。
- 清除镜像记忆不会改变当前视频的镜像开关状态。

### 许可证

本项目采用 MIT 许可证，详见 [LICENSE](LICENSE)。

Copyright © 2026 1532283941

### 致谢

- **[ChatGPT](https://chatgpt.com/) 6.2 Sol** — 本项目的共同开发者，参与技术分析、方案探索、代码实现、调试及优化。
- **[YTKACE](https://github.com/itzzace/ytkace)** — 为理解 YouTube 内部组件、播放器控制逻辑及原生设置框架提供了重要参考。

---

## English

YTMirror is a horizontal video mirroring tweak for YouTube on iOS, originally designed to help users observe movements and learn techniques in sports such as badminton. It can also be used in other situations where viewers prefer a familiar viewing orientation.

The tweak flips only the video image horizontally, without altering the player interface or other content, and preserves YouTube's original interface, interactions, and playback experience wherever possible.

This project was jointly developed by me and the [ChatGPT](https://chatgpt.com/) 6.2 Sol model. I define feature requirements, design interactions, validate the feasibility of proposed solutions, conduct real-device testing, and decide which technical approaches to adopt. ChatGPT handles technical analysis, solution exploration, coding, troubleshooting, and optimization. We completed the project together through ongoing discussions, comparative experiments, and iterative testing.

### Key Features

#### Video Mirroring

- Horizontally mirror regular videos and Shorts.
- Access the mirror button in the player controls.
- Flip only the video image without affecting the player interface or other interactions.
- Mirror progress-bar preview thumbnails when mirroring is enabled.
- Manage playback session state independently for regular videos, Shorts, and the floating player.

#### Mirror Memory

- Tap the mirror button to toggle mirroring for the current video.
- Long-press the mirror button to save or clear the current video's mirror memory.
- Automatically apply the saved mirror preference when reopening a remembered video.
- Manage mirror memories independently of the current playback session's mirror state.

#### Mirror Memory Management

- Access Mirror Memory from YouTube Settings.
- Identify remembered videos by their thumbnail, title, and creator.
- Sort mirror memories in reverse chronological order of addition.
- Search by video title or creator.
- Swipe left to clear individual memories, select multiple memories to clear them, or clear all memories.
- View the total number of remembered videos.
- Clearing a mirror memory does not change whether mirroring is enabled for the current video.

### License

This project is licensed under the MIT License. See [LICENSE](LICENSE).

Copyright © 2026 1532283941

### Acknowledgments

- **[ChatGPT](https://chatgpt.com/) 6.2 Sol** — Co-developer of this project, contributing to technical analysis, solution exploration, implementation, debugging, and optimization.
- **[YTKACE](https://github.com/itzzace/ytkace)** — An important reference for understanding YouTube's internal components, player control logic, and native settings framework.
