# YTMirror

[简体中文](#简体中文) · [English](#english)

## 简体中文

YTMirror 是为 iOS 版 YouTube 开发的水平镜像插件，适用于羽毛球等运动的动作观察和学习。它只翻转视频画面，不翻转整个播放器界面。

**当前版本：0.4.15**

### 功能

- 在播放器控件中提供镜像开关，Shorts 中也提供独立入口。
- 单击切换当前播放会话的镜像状态；长按记住或清除该视频的镜像偏好。
- 普通视频、Shorts、悬浮小播放器的播放会话状态分别管理。
- 镜像时同步处理进度预览画面；直播播放不提供镜像功能。
- 镜像偏好存储于设备本地，无额外服务器或账号。

### 安装与使用

1. 在 Releases 下载对应版本的 `YTMirror.dylib`，或通过下方步骤自行构建。
2. 使用与你的设备及应用环境兼容的动态库注入或侧载方式，将插件加载到你合法取得的 iOS YouTube 应用中。
3. 打开视频，点击镜像按钮；长按可以记住或清除该视频的偏好。

本仓库不提供 YouTube IPA、签名证书或注入工具。代码依赖 YouTube 的内部播放器结构；不同 YouTube/iOS 版本和注入环境的兼容性可能不同。插件原始版本已在开发者设备上验证，但没有完整设备/版本兼容矩阵。

### 构建

在 macOS 上安装带 iOS SDK 的 Xcode，运行：

```bash
bash build.sh
```

输出为 `YTMirror.dylib`（arm64，部署目标 iOS 17.0；部署目标不等于已验证的系统兼容范围）。也可在 GitHub Actions 中运行 **Build YTMirror** 工作流，并从对应运行的 Artifacts 下载。动态库使用临时签名，安装需要与自己的环境相匹配的签名方式。

## English

YTMirror is an iOS YouTube tweak for horizontal video mirroring, designed for studying movement and sports technique. It mirrors video rendering rather than the entire player interface.

**Current version: 0.4.15**

- Toggle mirroring for the current playback session, including Shorts.
- Long-press to remember or clear the preference for the current video.
- Separate playback-session state for regular videos, Shorts and the floating player.
- Mirror playback preview images; disable mirroring for live playback.
- Preferences remain on-device.

Download `YTMirror.dylib` from Releases, or build on macOS with Xcode and its iOS SDK using `bash build.sh`. The build also runs in GitHub Actions. Load the dynamic library into your lawfully obtained YouTube app using an injection or sideloading method compatible with your environment. No host app, signing credential or injection tool is included. The arm64 build target is iOS 17.0; this is not a tested compatibility guarantee. YouTube internal APIs can change at any time.

## Issues / 问题反馈

请提供插件、YouTube 和 iOS 版本，复现步骤及必要的截图。分享之前请移除个人信息。 Prefer reproducible reports; OS or upstream application bugs are not automatically worked around.

## License / 许可证

MIT — see [LICENSE](LICENSE). Copyright (c) 2026 153228.

Acknowledgment / 致谢：YTKACE was consulted as a reference for understanding YouTube's native player-control integration. 本项目不依赖安装 YTKACE。Third-party products and names belong to their respective owners; this is an independent project, not affiliated with YouTube or Google.
