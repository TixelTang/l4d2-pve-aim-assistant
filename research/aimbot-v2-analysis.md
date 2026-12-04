# Legacy Aimbot V2 review

The referenced `L4D2_Aimbot.sp` was inspected from the Pelipoika repository.

## Reusable ideas

- It separates target selection from command processing and calculates aim angles with `SubtractVectors` followed by `GetVectorAngles`.
- It uses `OnPlayerRunCmd` for the command hook and a trace filter for visibility checks.
- It orders hit groups so head, chest, and stomach can be preferred.

## Parts that need rewriting or independent validation

- `CBaseAnimating::GetBonePosition` is created through a custom GameData signature. The source does not prove that the signature, calling convention, or current Linux/Windows symbols remain valid.
- `g_iOffsetStudioHdr = FindSendPropInfo("CTerrorPlayer", "m_flexWeight") - 552` is a derived memory offset. It is version-sensitive and is unsafe as a foundation for a maintained plugin.
- Hitbox traversal reads `studiohdr`, hitbox-set, and `mstudiobbox_t` fields at fixed offsets such as `0xB0`, `0xC`, and `0x44`. Those offsets require an exact model/header layout and must not be guessed for another build.
- The plugin writes recoil and spread-related properties and can call `TeleportEntity`. Those behaviors are outside the read-only prototype and are intentionally excluded.
- The source assumes `m_nHitboxSet == 0` for the model path. That is a model-specific assumption and needs runtime evidence before reuse.

The prototype therefore uses supported entity properties and player eye positions. A later bone/hitbox module should be introduced only after a platform-specific GameData signature and a live-server test are available.
