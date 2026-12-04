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

## Windows 监听服视角测试

- 0.3.0 在 `c1m1_hotel` 加载成功。按住步行键后，客户端俯仰和偏航从约 `(2.00°, 4.00°)` 变为 `(8.38°, 5.00°)`。服务端记录了一次约 6° 的中间修正，符合 180°/秒的默认限速和此次测试的 tick 间隔。
- 只写 `OnPlayerRunCmd` 的对照构建把服务端视角改为约 `(-2.86°, 0.48°)`，客户端 `getpos` 仍报告约 `(2.00°, 4.00°)`。Windows 监听服的视角同步保留了只更新角度的 `TeleportEntity` 调用。
- 角度更新前后读取持枪玩家的 `m_flNextPrimaryAttack`、`m_flNextSecondaryAttack` 和 `m_flNextAttack`，三个测试值的差均为 `0.000` 秒。该检查覆盖测试用手枪和一次角度更新。
- 0.3.1 在同一张地图通过脚本化输入复测。预览识别到约 149 个 Source 单位外的普通感染者，初始俯仰和偏航误差为 `(-3.98°, -7.75°)`。按住步行键后，客户端视角从约 `(2.00°, 4.00°)` 转到 `(-1.98°, -3.75°)`，预览误差收敛至显示精度内的 `(0.00°, 0.00°)`。
- 只启用个人开关时视角保持原位。松开步行键并手动把视角移回初始角度后，视角保持在初始角度。单独按住步行键没有触发 `weapon_fire`，加上玩家开火输入后记录 1 次开火，手枪弹匣从 15 发减至 14 发。

## 验证范围

- `OnPlayerRunCmdPost` 的实测范围是服务器收到真人输入。当前实验的头部结果是引擎命中组返回的表面点。
- Windows 本地监听服的主机视角已实测。远程共同游戏的客户端、Windows 专用服和 Linux 服务端仍待实测。
- Left4DHooks 已安装。0.2.0 探针的运行依赖为 SourceMod 和 SDKTools。
