# Interface and environment validation

## Local files

The Windows test installation used the Steam edition of Left 4 Dead 2. MetaMod:Source, SourceMod, Left4DHooks, and the probe were installed under `left4dead2/addons`.

The project was compiled with SourceMod `1.12.0-git7264` headers and compiler. MetaMod:Source `1.12.0-git1231`, SourceMod `1.12.0-git7264`, and Left4DHooks `1.175` were obtained from their official GitHub release/source repositories. The game directory now contains those runtime files and the compiled probe.

## Interfaces used by the prototype

- `OnPluginStart`, `RegAdminCmd`, `CreateTimer`, `OnConfigsExecuted`, `OnMapEnd`, and `OnPlayerRunCmdPost` from SourceMod.
- `IsValidEntity`, `GetEntityClassname`, `FindEntityByClassname`, `GetEntProp`, `GetEntPropVector`, `HasEntProp`, `LookupEntityAttachment`, `GetEntityAttachment`, `TR_ClipRayToEntity`, `TR_GetHitGroup`, and `TR_GetEndPosition` from SDKTools.
- `GetClientTeam`, `IsClientInGame`, `IsPlayerAlive`, `GetClientAbsOrigin`, and `IsDedicatedServer` from SourceMod/SDKTools.

## Windows 监听服实测

- 2026-12-04 从 Steam 启动本地地图 `c1m1_hotel`，游戏 Build 10097，SourceMod 1.12.0.7264。日志确认 0.2.0 加载，并收到 `OnPlayerRunCmdPost received: dedicated=0 client=1 cmd=1`。
- 18:43:39 和 18:43:44 各扫描到 30 个普通感染者并输出世界坐标，分别确认 25 个和 22 个头部 Hitbox 表面命中。失败的样本记录为 `no_head_hit_in_samples`。采样结果由姿态和射线位置决定，无法据此推断所有动画姿态的覆盖率。
- 18:45:50 的补充测试手动生成了 Hunter 和 Witch。一次扫描共记录 32 个实体，其中普通感染者 30 个、Hunter 1 个、Witch 1 个。头部命中共 19 个，其中普通感染者 18 个、Witch 1 个。Hunter 的类型和世界坐标读取成功，当前姿态下的头部采样失败。
- 控制台确认 MetaMod:Source build 1231 通过 Valve Server Plugin 接口加载，Left4DHooks 1.175 的状态为 `running`。
- 日志位于游戏目录的 `left4dead2/console.log` 与 `left4dead2/addons/sourcemod/logs/L20261204.log`。SourceMod 自带的 `nextmap.smx` 报告游戏不兼容，0.2.0 探针仍成功执行扫描。

## 验证范围

- `OnPlayerRunCmdPost` 的实测范围是服务器收到真人输入。当前实验的头部结果是引擎命中组返回的表面点。
- 当前游戏安装包含 `left4dead2.exe`，专用服需要单独的 SRCDS 安装。Windows 专用服、Linux 服务端和客户端视角控制仍待实测。
- Left4DHooks 已安装。0.2.0 探针的运行依赖为 SourceMod 和 SDKTools。
