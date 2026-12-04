#define AIM_SCAN_INTERVAL 0.10

ConVar g_AimEnabled;
ConVar g_AimFov;
ConVar g_AimDistance;
ConVar g_AimSpeed;
ConVar g_AimMode;
ConVar g_AimLog;
ConVar g_AimLan;
ConVar g_AimGameMode;
bool g_AimLocalPvE;
bool g_AimArmed[MAXPLAYERS + 1];
bool g_AimApplied[MAXPLAYERS + 1];
bool g_AimReported[MAXPLAYERS + 1];
int g_AimTarget[MAXPLAYERS + 1];
float g_AimPoint[MAXPLAYERS + 1][3];
float g_NextAimScan[MAXPLAYERS + 1];
float g_AimInputAngles[MAXPLAYERS + 1][3];

void InitAimController()
{
    g_AimEnabled = CreateConVar("l4d2_aim_enable", "0", "Allow aim assistance in LAN PvE.", FCVAR_NONE, true, 0.0, true, 1.0);
    g_AimFov = CreateConVar("l4d2_aim_fov", "12.0", "Aim cone half-angle in degrees.", FCVAR_NONE, true, 1.0, true, 45.0);
    g_AimDistance = CreateConVar("l4d2_aim_distance", "1200.0", "Maximum range in Source units.", FCVAR_NONE, true, 64.0, true, 3000.0);
    g_AimSpeed = CreateConVar("l4d2_aim_speed", "180.0", "Maximum angular correction in degrees per second.", FCVAR_NONE, true, 15.0, true, 720.0);
    g_AimMode = CreateConVar("l4d2_aim_mode", "0", "Target order: 0 closest to view, 1 nearest, 2 special first.", FCVAR_NONE, true, 0.0, true, 2.0);
    g_AimLog = CreateConVar("l4d2_aim_log", "0", "Log the first correction for each acquired target.", FCVAR_NONE, true, 0.0, true, 1.0);
    g_AimLan = FindConVar("sv_lan");
    g_AimGameMode = FindConVar("mp_gamemode");
    g_AimEnabled.AddChangeHook(OnAimContextChanged);
    if (g_AimLan != null && g_AimGameMode != null)
    {
        g_AimLan.AddChangeHook(OnAimContextChanged);
        g_AimGameMode.AddChangeHook(OnAimContextChanged);
    }
    RefreshAimContext();
    RegConsoleCmd("sm_aimassist", CommandAimToggle, "Toggle your aim assist. Hold the walk key to use it.");
}

void BuildAimQuery(AimQuery query, int observer, const float angles[3])
{
    InitAimQuery(query, observer, angles, g_AimFov.FloatValue, g_AimDistance.FloatValue, view_as<AimSelectionMode>(g_AimMode.IntValue));
}

public void OnAimContextChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    RefreshAimContext();
    if (!g_AimLocalPvE)
    {
        for (int client = 1; client <= MaxClients; client++)
        {
            DisarmAimClient(client);
        }
    }
}

void RefreshAimContext()
{
    g_AimLocalPvE = false;
    if (!g_AimEnabled.BoolValue || g_AimLan == null || !g_AimLan.BoolValue || g_AimGameMode == null)
    {
        return;
    }
    char mode[32];
    g_AimGameMode.GetString(mode, sizeof(mode));
    g_AimLocalPvE = StrEqual(mode, "coop", false) || StrEqual(mode, "realism", false)
        || StrEqual(mode, "survival", false) || StrEqual(mode, "singleplayer", false);
}

public Action CommandAimToggle(int client, int args)
{
    int player = ResolveAimClient(client);
    if (player == 0 || !IsClientInGame(player) || IsFakeClient(player))
    {
        ReplyToCommand(client, "[Aim] Run this command as a player in the local campaign.");
        return Plugin_Handled;
    }
    if (!g_AimLocalPvE)
    {
        ReplyToCommand(client, "[Aim] Requires l4d2_aim_enable 1, sv_lan 1 and a supported PvE mode.");
        return Plugin_Handled;
    }

    g_AimArmed[player] = !g_AimArmed[player];
    ResetAimTarget(player);
    ReplyToCommand(client, g_AimArmed[player]
        ? "[Aim] Enabled for you. Hold your walk key to assist."
        : "[Aim] Disabled for you.");
    return Plugin_Handled;
}

void DisarmAimClient(int client)
{
    g_AimArmed[client] = false;
    ResetAimTarget(client);
}

void ResetAimTarget(int client)
{
    g_AimTarget[client] = INVALID_ENT_REFERENCE;
    g_NextAimScan[client] = 0.0;
    g_AimReported[client] = false;
    g_AimApplied[client] = false;
}

bool CanAim(int client)
{
    if (!IsClientInGame(client) || IsFakeClient(client) || GetClientTeam(client) != TEAM_SURVIVOR
        || !IsPlayerAlive(client) || GetEntityMoveType(client) == MOVETYPE_LADDER)
    {
        return false;
    }
    if (GetEntProp(client, Prop_Send, "m_isIncapacitated") != 0
        || GetEntProp(client, Prop_Send, "m_isHangingFromLedge") != 0)
    {
        return false;
    }

    static const char pinProps[][] = {"m_tongueOwner", "m_pounceAttacker", "m_jockeyAttacker", "m_carryAttacker", "m_pummelAttacker"};
    for (int index = 0; index < sizeof(pinProps); index++)
    {
        if (HasEntProp(client, Prop_Send, pinProps[index]) && GetEntPropEnt(client, Prop_Send, pinProps[index]) > 0)
        {
            return false;
        }
    }
    return true;
}

public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float velocity[3],
    float angles[3], int &weapon, int &subtype, int &cmdnum, int &tickcount, int &seed, int mouse[2])
{
    if (!g_AimLocalPvE || !g_AimArmed[client])
    {
        return Plugin_Continue;
    }
    g_AimApplied[client] = false;
    if ((buttons & IN_SPEED) == 0 || !CanAim(client))
    {
        ResetAimTarget(client);
        return Plugin_Continue;
    }

    AimQuery query;
    BuildAimQuery(query, client, angles);
    float point[3];
    if (!UpdateAimTarget(query, point))
    {
        return Plugin_Continue;
    }

    float pitch, yaw;
    GetAimDelta(query.eye, point, angles, pitch, yaw);
    float error = SquareRoot(pitch * pitch + yaw * yaw);
    if (error <= 0.15)
    {
        return Plugin_Continue;
    }

    float maxStep = g_AimSpeed.FloatValue * GetTickInterval();
    float scale = error > maxStep ? maxStep / error : 1.0;
    g_AimInputAngles[client] = angles;
    angles[0] = NormalizeAimAngle(angles[0] + pitch * scale);
    angles[1] = NormalizeAimAngle(angles[1] + yaw * scale);
    TeleportEntity(client, NULL_VECTOR, angles, NULL_VECTOR);
    g_AimApplied[client] = true;
    return Plugin_Continue;
}

bool UpdateAimTarget(AimQuery query, float point[3])
{
    int client = query.observer;
    int target = EntRefToEntIndex(g_AimTarget[client]);
    if (target > 0 && (target <= MaxClients ? IsActiveSpecialInfected(target) : IsAliveNonPlayerEntity(target))
        && TraceVisibleHead(query, target, g_AimPoint[client], point))
    {
        g_AimPoint[client] = point;
        return true;
    }

    float now = GetGameTime();
    if (now < g_NextAimScan[client])
    {
        return false;
    }
    g_NextAimScan[client] = now + AIM_SCAN_INTERVAL;
    // Resample a moving target before considering a switch.
    if (target > 0 && (target <= MaxClients ? IsActiveSpecialInfected(target) : IsAliveNonPlayerEntity(target))
        && FindVisibleHead(query, target, point))
    {
        g_AimPoint[client] = point;
        return true;
    }

    target = SelectAimTarget(query, point);
    int reference = target > 0 ? EntIndexToEntRef(target) : INVALID_ENT_REFERENCE;
    if (reference != g_AimTarget[client])
    {
        g_AimReported[client] = false;
        g_AimTarget[client] = reference;
    }
    if (target == 0)
    {
        return false;
    }
    g_AimPoint[client] = point;
    return true;
}

void GetAimDelta(const float eye[3], const float point[3], const float angles[3], float &pitch, float &yaw)
{
    float direction[3], desired[3];
    MakeVectorFromPoints(eye, point, direction);
    GetVectorAngles(direction, desired);
    pitch = NormalizeAimAngle(desired[0] - angles[0]);
    yaw = NormalizeAimAngle(desired[1] - angles[1]);
}

float NormalizeAimAngle(float degrees)
{
    return degrees - 360.0 * float(RoundToFloor((degrees + 180.0) / 360.0));
}

void LogAimApplied(int client, const float angles[3])
{
    if (!g_AimApplied[client] || g_AimReported[client] || !g_AimLog.BoolValue)
    {
        return;
    }
    float actual[3];
    if (!GetClientEyeAngles(client, actual))
    {
        return;
    }
    g_AimReported[client] = true;
    LogMessage("Aim applied: client=%d target=%d from=(%.2f %.2f) command=(%.2f %.2f) server_view=(%.2f %.2f)",
        client, EntRefToEntIndex(g_AimTarget[client]), g_AimInputAngles[client][0], g_AimInputAngles[client][1],
        angles[0], angles[1], actual[0], actual[1]);
}
