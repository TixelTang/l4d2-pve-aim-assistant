# L4D2 PvE Aim Assistant

A SourceMod plugin for local Left 4 Dead 2 PvE campaigns. It includes infected and head-hitbox diagnostics and an opt-in aim assist that uses the player's walk key.

The project builds with SourcePawn 1.12. See the [Windows listen-server test results](research/interface-validation.md) for the features exercised in game.

## Contents

- `addons/sourcemod/scripting/l4d2_aimassistant_probe.sp` is the plugin entry point.
- `addons/sourcemod/scripting/modules/` contains target selection and aim control.
- [Development log](research/development-log.md) records the project history and current status.
- `research/aimbot-v2-analysis.md` records the legacy implementation review and compatibility risks.
- `research/interface-validation.md` records the interfaces validated in source and the local installation check.

## Commands and configuration

- Set `sv_lan 1` before starting a local PvE map, then set `l4d2_aim_enable 1` in the server console. The default is `0`.
- Each player can run `sm_aimassist` to opt in or out. While opted in, holding the walk key (`+speed`, usually Shift) activates assistance.
- `l4d2_aim_fov`, `l4d2_aim_distance`, and `l4d2_aim_speed` control the cone half-angle, maximum range, and angular correction rate.
- `l4d2_aim_mode` selects the target order. `0` picks the target closest to the current view, `1` picks the nearest, and `2` prioritizes special infected.
- `sm_l4d2aim_preview` shows the target type, distance in Source units, confirmed head hit, and signed pitch and yaw error in degrees.
- `sm_l4d2aim_scan` runs an immediate scan. The command is restricted to server operators.
- `l4d2_aim_debug 1` enables periodic scans.
- `l4d2_aim_scan_interval 2.0` controls the periodic scan interval.

The plugin writes diagnostics to the server console and the SourceMod log. `head_hit` with `source=trace_hitgroup_head` is the world-space surface point returned by a trace that hit group 1. The trace clips to one entity and measures its model geometry. `head_hit=unavailable(...)` records a sampling or property failure.

## Build and installation

Install [MetaMod:Source](https://www.metamodsource.net/) and [SourceMod](https://www.sourcemod.net/) for the server platform. The plugin uses SDKTools from SourceMod.

From the repository root in PowerShell, point `$scripting` at the SourceMod 1.12 `addons/sourcemod/scripting` directory and run the compiler.

```powershell
$scripting = 'C:\path\to\sourcemod\addons\sourcemod\scripting'
New-Item -ItemType Directory -Force 'addons/sourcemod/plugins' | Out-Null
& (Join-Path $scripting 'spcomp.exe') `
    -i (Join-Path $scripting 'include') `
    -o 'addons/sourcemod/plugins/l4d2_aimassistant_probe.smx' `
    'addons/sourcemod/scripting/l4d2_aimassistant_probe.sp'
```

Copy the resulting `.smx` into `left4dead2/addons/sourcemod/plugins/` in the server installation.

For a local listen server, launch through Steam with `-insecure -console +con_enable 1 +sv_lan 1`. Restart the game with these launch arguments if it shows the Valve server plugin warning. For a one-click local campaign, append `+map c1m1_hotel` and put the arguments after `-applaunch 550` in a separate Steam shortcut. The `-insecure` session cannot join VAC-secured servers.

Start a local listen server or dedicated server, wait for the Director to spawn infected, then run `sm_l4d2aim_scan` from the server console or an operator client. A successful scan prints counts and one line per detected infected entity. After replacing an already-loaded `.smx`, restart the game process or run `sm plugins reload l4d2_aimassistant_probe` in the server console.
