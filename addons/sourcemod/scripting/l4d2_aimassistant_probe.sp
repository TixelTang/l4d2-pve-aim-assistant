#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>

#define TEAM_INFECTED 3
#define TEAM_SURVIVOR 2
#define HITGROUP_HEAD 1

ConVar g_ScanEnabled;
ConVar g_ScanInterval;
Handle g_ScanTimer;
bool g_MapReady;
bool g_CommandSeen;

#include "modules/l4d2_target_selector.inc"
#include "modules/l4d2_aim_controller.inc"

public Plugin myinfo =
{
    name = "L4D2 PvE Aim Assistant",
    author = "Tang / Codex",
    description = "Local cooperative aim assistance and infected diagnostics",
    version = "0.3.1",
    url = ""
};

public void OnPluginStart()
{
    if (GetEngineVersion() != Engine_Left4Dead2)
    {
        SetFailState("This plugin requires Left 4 Dead 2.");
    }

    g_ScanEnabled = CreateConVar("l4d2_aim_debug", "0", "Enable periodic infected scans.", FCVAR_NONE, true, 0.0, true, 1.0);
    g_ScanInterval = CreateConVar("l4d2_aim_scan_interval", "2.0", "Periodic scan interval in seconds.", FCVAR_NONE, true, 1.0, true, 30.0);
    g_ScanEnabled.AddChangeHook(OnScanSettingChanged);
    g_ScanInterval.AddChangeHook(OnScanSettingChanged);
    RegAdminCmd("sm_l4d2aim_scan", CommandScan, ADMFLAG_GENERIC, "Log infected and head-hitbox samples.");
    RegAdminCmd("sm_l4d2aim_preview", CommandPreview, ADMFLAG_GENERIC, "Preview an aim target from the current view.");
    InitAimController();
    AutoExecConfig(true, "l4d2_aimassistant_probe");
    LogMessage("Aim Assistant 0.3.1 loaded.");
}

public void OnConfigsExecuted()
{
    g_MapReady = true;
    RefreshScanTimer();
}

public void OnMapEnd()
{
    g_CommandSeen = false;
    g_MapReady = false;
    delete g_ScanTimer;
    for (int client = 1; client <= MaxClients; client++)
    {
        ResetAimTarget(client);
    }
}

public void OnScanSettingChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    RefreshScanTimer();
}

void RefreshScanTimer()
{
    delete g_ScanTimer;
    if (g_MapReady && g_ScanEnabled.BoolValue)
    {
        g_ScanTimer = CreateTimer(g_ScanInterval.FloatValue, TimerScan, _, TIMER_REPEAT);
    }
}

public void OnPlayerRunCmdPost(int client, int buttons, int impulse, const float velocity[3],
    const float angles[3], int weapon, int subtype, int cmdnum, int tickcount, int seed, const int mouse[2])
{
    LogAimApplied(client, angles);
    if (g_CommandSeen || !IsClientInGame(client) || IsFakeClient(client))
    {
        return;
    }

    g_CommandSeen = true;
    LogMessage("OnPlayerRunCmdPost received: dedicated=%d client=%d cmd=%d",
        IsDedicatedServer(), client, cmdnum);
}

public void OnClientDisconnect(int client)
{
    DisarmAimClient(client);
}

public Action CommandScan(int client, int args)
{
    int total = ScanInfected();
    if (client != 0)
    {
        ReplyToCommand(client, "Logged %d infected entities. See server console or SourceMod log.", total);
    }
    return Plugin_Handled;
}

public Action TimerScan(Handle timer)
{
    ScanInfected();
    return Plugin_Continue;
}

int ScanInfected()
{
    int special, common, witches, headHits;
    LogMessage("Scan begin: dedicated=%d", IsDedicatedServer());

    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsActiveSpecialInfected(client))
        {
            continue;
        }

        char type[32];
        GetSpecialType(client, type, sizeof(type));
        LogInfected(client, type, headHits);
        special++;
    }

    common = ScanClass("infected", "common", headHits);
    witches = ScanClass("witch", "witch", headHits);
    int total = special + common + witches;
    LogMessage("Scan end: total=%d common=%d special=%d witch=%d head_hits=%d", total, common, special, witches, headHits);
    return total;
}

int ScanClass(const char[] classname, const char[] type, int &headHits)
{
    int count;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, classname)) != -1)
    {
        if (!IsAliveNonPlayerEntity(entity))
        {
            continue;
        }

        LogInfected(entity, type, headHits);
        count++;
    }
    return count;
}

bool IsActiveSpecialInfected(int client)
{
    return IsClientInGame(client) && GetClientTeam(client) == TEAM_INFECTED && IsPlayerAlive(client)
        && (!HasEntProp(client, Prop_Send, "m_isGhost") || GetEntProp(client, Prop_Send, "m_isGhost") == 0);
}

bool IsAliveNonPlayerEntity(int entity)
{
    return IsValidEntity(entity)
        && (!HasEntProp(entity, Prop_Data, "m_lifeState") || GetEntProp(entity, Prop_Data, "m_lifeState") == 0);
}

bool GetInfectedOrigin(int entity, float origin[3])
{
    if (entity <= MaxClients)
    {
        GetClientAbsOrigin(entity, origin);
        return true;
    }
    if (!HasEntProp(entity, Prop_Data, "m_vecAbsOrigin"))
    {
        return false;
    }
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
    return true;
}

void GetSpecialType(int client, char[] buffer, int maxlen)
{
    int zombieClass = HasEntProp(client, Prop_Send, "m_zombieClass")
        ? GetEntProp(client, Prop_Send, "m_zombieClass") : -1;
    switch (zombieClass)
    {
        case 1: strcopy(buffer, maxlen, "smoker");
        case 2: strcopy(buffer, maxlen, "boomer");
        case 3: strcopy(buffer, maxlen, "hunter");
        case 4: strcopy(buffer, maxlen, "spitter");
        case 5: strcopy(buffer, maxlen, "jockey");
        case 6: strcopy(buffer, maxlen, "charger");
        case 8: strcopy(buffer, maxlen, "tank");
        default: Format(buffer, maxlen, "special_class_%d", zombieClass);
    }
}

void LogInfected(int entity, const char[] type, int &headHits)
{
    char classname[64];
    GetEntityClassname(entity, classname, sizeof(classname));

    float origin[3];
    if (!GetInfectedOrigin(entity, origin))
    {
        LogMessage("ent=%d class=%s type=%s origin=unavailable(abs_origin)", entity, classname, type);
        return;
    }

    char reason[32];
    float headHit[3];
    if (TryHeadHitbox(entity, origin, headHit, reason, sizeof(reason)))
    {
        headHits++;
        LogMessage("ent=%d class=%s type=%s origin=(%.1f %.1f %.1f) head_hit=(%.1f %.1f %.1f) source=trace_hitgroup_head",
            entity, classname, type, origin[0], origin[1], origin[2], headHit[0], headHit[1], headHit[2]);
    }
    else
    {
        LogMessage("ent=%d class=%s type=%s origin=(%.1f %.1f %.1f) head_hit=unavailable(%s)",
            entity, classname, type, origin[0], origin[1], origin[2], reason);
    }
}

bool TryHeadHitbox(int entity, const float origin[3], float hit[3], char[] reason, int reasonLen)
{
    if (!HasEntProp(entity, Prop_Send, "m_vecMins") || !HasEntProp(entity, Prop_Send, "m_vecMaxs"))
    {
        strcopy(reason, reasonLen, "missing_bounds");
        return false;
    }

    float mins[3], maxs[3], sample[3];
    GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
    float height = maxs[2] - mins[2];
    if (height <= 0.0)
    {
        strcopy(reason, reasonLen, "invalid_bounds");
        return false;
    }

    int attachment = LookupEntityAttachment(entity, "eyes");
    float angles[3];
    if (attachment > 0 && GetEntityAttachment(entity, attachment, sample, angles)
        && TraceHeadSample(entity, sample, hit))
    {
        return true;
    }

    sample[0] = origin[0] + (mins[0] + maxs[0]) * 0.5;
    sample[1] = origin[1] + (mins[1] + maxs[1]) * 0.5;
    static const float fractions[] = {0.92, 0.85, 0.98, 0.77, 0.69, 0.61};
    for (int i = 0; i < sizeof(fractions); i++)
    {
        sample[2] = origin[2] + mins[2] + height * fractions[i];
        if (TraceHeadSample(entity, sample, hit))
        {
            return true;
        }
    }

    strcopy(reason, reasonLen, "no_head_hit_in_samples");
    return false;
}

bool TraceHeadSample(int entity, const float sample[3], float hit[3])
{
    // Clip only to this entity. The result describes model geometry, independently of the map.
    float start[3], end[3];
    for (int axis = 0; axis < 2; axis++)
    {
        start = sample;
        end = sample;
        start[axis] -= 96.0;
        end[axis] += 96.0;
        for (int direction = 0; direction < 2; direction++)
        {
            if (direction == 0)
            {
                TR_ClipRayToEntity(start, end, MASK_SHOT, RayType_EndPoint, entity);
            }
            else
            {
                TR_ClipRayToEntity(end, start, MASK_SHOT, RayType_EndPoint, entity);
            }

            if (TR_DidHit() && !TR_StartSolid() && TR_GetEntityIndex() == entity && TR_GetHitGroup() == HITGROUP_HEAD)
            {
                TR_GetEndPosition(hit);
                return true;
            }
        }
    }
    return false;
}
