# L4D2 PvE Aim Assistant 开发记录

这个项目探索如何用 SourceMod 为《Left 4 Dead 2》本地 PvE 战役提供瞄准辅助。设计目标是按住按键时，向当前视野内、引擎能确认头部命中的感染者平滑转向，射击由玩家自己控制。

## 2026-11-29 · 技术调研与原型

- 审阅 Pelipoika 的 Aimbot V2。它通过自定义 GameData 调用 `GetBonePosition`，并按固定布局读取 Studio Header 和 Hitbox。项目选用 SourceMod 的实体属性和 SDKTools 射线接口，减少对游戏二进制布局的依赖。 [Aimbot V2 源码](https://github.com/Pelipoika/The-unfinished-and-abandoned/blob/master/L4D2_Aimbot.sp) · [SDKTools 文档](https://sm.alliedmods.net/new-api/sdktools)
- 0.1.0 在 Windows 本地监听服加载，记录到普通感染者的创建事件。最初使用眼位和包围盒测试坐标读取，随后将校验标准改为引擎返回头部命中组。
- 0.2.0 将诊断射线裁剪到单个实体。只有引擎返回头部命中组时才记录表面命中点，其他样本记录失败原因。模型采样点与玩家视角的可见性是两项独立检查。 [SDKTools 射线接口](https://sm.alliedmods.net/new-api/sdktools_trace)

## 2026-12-04 · Windows 监听服验证

通过 Steam 启动 `c1m1_hotel`。游戏 Build 10097，MetaMod:Source build 1231，SourceMod 1.12.0.7264，Left4DHooks 1.175。确认 0.2.0 已加载，并收到真人玩家的 `OnPlayerRunCmdPost` 回调。该回调验证的是服务器收到玩家输入。 [SourceMod 发布版本](https://github.com/alliedmodders/sourcemod/releases/tag/1.12.0.7264) · [玩家命令回调](https://sm.alliedmods.net/new-api/sdktools_hooks/OnPlayerRunCmdPost)

| 实验 | 读取实体 | 确认头部命中 |
| --- | --- | --- |
| 普通感染者，第 1 次扫描 | 30 | 25 |
| 普通感染者，第 2 次扫描 | 30 | 22 |
| 混合实体扫描 | 30 个普通感染者、1 个 Hunter、1 个 Witch | 18 个普通感染者、1 个 Witch |

Hunter 的类型和世界坐标读取成功，当前姿态的头部射线采样未命中。上述数字来自单张地图的几次扫描，实际覆盖率还随模型和姿态变化。

## 现有项目对比

- L4D2 无障碍模组实现了感染者优先级、按键锁定和服务端转视角。它通过实体位置和高度偏移选取瞄点。 [锁定模块源码](https://github.com/liliancoghlan1-tech/L4D2-access-incomplete/blob/main/plugin/src/nvda_menus.sp#L488-L669)
- Shooting Gallery Aimbot 使用 SourceMod 处理玩家命令，目标为黑色狂欢节射击摊的靶牌。 [1.3.0 发布页](https://github.com/ijre/L4D2_ShootingGalleryAimbot/releases/tag/1.3.0)
- Harry 的 `l4d_aimbot` 面向战役感染者，作者以私人付费插件提供，公开页面包含功能说明和配置。 [插件说明](https://github.com/fbef0102/Game-Private_Plugin/blob/main/L4D_%E6%8F%92%E4%BB%B6/Nothing_Impossible_%E7%84%A1%E7%90%86%E6%94%B9%E9%80%A0%E7%89%88/l4d_aimbot/readme.md)

## 当前进度

0.3.0 已编译并部署到本地游戏目录。代码包含三种目标排序方式、从玩家眼位验证头部可见性的逻辑、对同一目标的短时保持，以及按住步行键时的限速转向。辅助默认关闭，启用后仍需玩家主动打开个人开关。

游戏内转向效果、开火手感、其他特感模型及专用服兼容性仍待验证。
