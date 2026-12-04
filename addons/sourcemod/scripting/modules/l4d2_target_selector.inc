enum AimSelectionMode
{
    AimClosestToView = 0,
    AimNearest,
    AimSpecialFirst
};

enum struct AimQuery
{
    int observer;
    float eye[3];
    float forwardVector[3];
    float minDot;
    float broadPhaseDot;
    float maxDistance;
    AimSelectionMode mode;
}

public Action CommandPreview(int client, int args)
{
    int observer = ResolveAimClient(client);
    float angles[3];
    if (observer == 0 || !IsPlayerAlive(observer) || !GetClientEyeAngles(observer, angles))
    {
        ReplyToCommand(client, "[Aim] A live player view is required.");
        return Plugin_Handled;
    }

    AimQuery query;
    BuildAimQuery(query, observer, angles);
    float point[3];
    int entity = SelectAimTarget(query, point);
    if (entity == 0)
    {
        ReplyToCommand(client, "[Aim] No visible infected head in range.");
        return Plugin_Handled;
    }

    char type[32] = "common";
    if (entity <= MaxClients)
    {
        GetSpecialType(entity, type, sizeof(type));
    }

    float pitch, yaw;
    GetAimDelta(query.eye, point, angles, pitch, yaw);
    ReplyToCommand(client, "[Aim] Preview entity=%d type=%s distance=%.1f head=(%.1f %.1f %.1f) delta=(%.2f %.2f) deg",
        entity, type, GetVectorDistance(query.eye, point), point[0], point[1], point[2], pitch, yaw);
    return Plugin_Handled;
}

int ResolveAimClient(int client)
{
    if (client != 0 || IsDedicatedServer())
    {
        return client;
    }

    char address[64];
    for (int index = 1; index <= MaxClients; index++)
    {
        if (IsClientInGame(index) && !IsFakeClient(index)
            && GetClientIP(index, address, sizeof(address))
            && (StrEqual(address, "127.0.0.1") || StrEqual(address, "loopback") || StrEqual(address, "::1")))
        {
            return index;
        }
    }
    return 0;
}

void InitAimQuery(AimQuery query, int observer, const float angles[3], float fov, float distance, AimSelectionMode mode)
{
    query.observer = observer;
    GetClientEyePosition(observer, query.eye);
    GetAngleVectors(angles, query.forwardVector, NULL_VECTOR, NULL_VECTOR);
    query.minDot = Cosine(DegToRad(fov));
    query.broadPhaseDot = Cosine(DegToRad(fov + 25.0));
    query.maxDistance = distance;
    query.mode = mode;
}

int SelectAimTarget(AimQuery query, float bestPoint[3])
{
    int bestTarget;
    float bestScore = -1.0e9;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsActiveSpecialInfected(client))
        {
            ConsiderAimTarget(query, client, bestTarget, bestScore, bestPoint);
        }
    }
    if (query.mode == AimSpecialFirst && bestTarget != 0)
    {
        return bestTarget;
    }

    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "infected")) != -1)
    {
        if (IsAliveNonPlayerEntity(entity))
        {
            ConsiderAimTarget(query, entity, bestTarget, bestScore, bestPoint);
        }
    }
    return bestTarget;
}

void ConsiderAimTarget(AimQuery query, int entity, int &bestTarget, float &bestScore, float bestPoint[3])
{
    float point[3];
    if (!FindVisibleHead(query, entity, point))
    {
        return;
    }

    float direction[3];
    MakeVectorFromPoints(query.eye, point, direction);
    float distance = NormalizeVector(direction, direction);
    float score = query.mode == AimNearest ? -distance : GetVectorDotProduct(query.forwardVector, direction);
    if (score > bestScore)
    {
        bestScore = score;
        bestTarget = entity;
        bestPoint = point;
    }
}

bool FindVisibleHead(AimQuery query, int entity, float head[3])
{
    float origin[3], mins[3], maxs[3];
    if (!GetInfectedOrigin(entity, origin)
        || !HasEntProp(entity, Prop_Send, "m_vecMins")
        || !HasEntProp(entity, Prop_Send, "m_vecMaxs"))
    {
        return false;
    }

    GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
    float height = maxs[2] - mins[2];
    if (height <= 0.0)
    {
        return false;
    }

    float center[3], direction[3];
    for (int axis = 0; axis < 3; axis++)
    {
        center[axis] = origin[axis] + (mins[axis] + maxs[axis]) * 0.5;
    }
    MakeVectorFromPoints(query.eye, center, direction);
    float distance = NormalizeVector(direction, direction);
    // Close targets can have a large angle between their body center and head.
    if (distance > query.maxDistance + 96.0
        || (distance > 96.0 && GetVectorDotProduct(query.forwardVector, direction) < query.broadPhaseDot))
    {
        return false;
    }

    float sample[3], angles[3];
    int attachment = LookupEntityAttachment(entity, "eyes");
    if (attachment > 0 && GetEntityAttachment(entity, attachment, sample, angles)
        && TraceVisibleHead(query, entity, sample, head))
    {
        return true;
    }
    if (entity <= MaxClients)
    {
        GetClientEyePosition(entity, sample);
        if (TraceVisibleHead(query, entity, sample, head))
        {
            return true;
        }
    }

    sample = center;
    static const float heightFractions[] = {0.92, 0.82, 0.98, 0.72, 0.62, 0.52};
    for (int index = 0; index < sizeof(heightFractions); index++)
    {
        sample[2] = origin[2] + mins[2] + height * heightFractions[index];
        if (TraceVisibleHead(query, entity, sample, head))
        {
            return true;
        }
    }
    return false;
}

bool TraceVisibleHead(AimQuery query, int target, const float sample[3], float hit[3])
{
    float direction[3];
    MakeVectorFromPoints(query.eye, sample, direction);
    if (NormalizeVector(direction, direction) <= 0.001
        || GetVectorDotProduct(query.forwardVector, direction) < query.minDot)
    {
        return false;
    }

    float end[3];
    ScaleVector(direction, query.maxDistance);
    AddVectors(query.eye, direction, end);
    TR_TraceRayFilter(query.eye, end, MASK_SHOT, RayType_EndPoint, AimTraceFilter, query.observer);
    if (!TR_DidHit() || TR_StartSolid() || TR_GetEntityIndex() != target || TR_GetHitGroup() != HITGROUP_HEAD)
    {
        return false;
    }
    TR_GetEndPosition(hit);
    return true;
}

public bool AimTraceFilter(int entity, int contentsMask, any observer)
{
    return entity != observer;
}
