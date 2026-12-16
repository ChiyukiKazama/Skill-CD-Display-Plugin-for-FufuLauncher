#pragma once
#include <cstdint>
#include <cstddef>

namespace Patterns
{
    struct Method { uintptr_t rva; const char* bytes; };
    struct SkillCooldownLayout
    {
        size_t TeamRows;
        size_t SkillStates;
        size_t AvatarGuid;
        uintptr_t AvatarEntityType;
        size_t VTable;
        size_t SkillConfig;
        size_t SpecialEnergyType;
        size_t OtherSpecialEnergyType;
        size_t FightProperties;
        size_t SpecialEnergyMask;
        size_t CurrentSpecialEnergy;
        size_t CurrentEnergy;
        size_t EnergyCapacity;
        uintptr_t BurstEnergyRedirectFlag;
    };
    struct SkillCooldownProfile
    {
        const char* name;
        const wchar_t* executableName;
        uint32_t Timestamp;
        uint32_t ImageSize;
        uintptr_t ChargeNamePrefix;
        uintptr_t ChargeImageType;
        SkillCooldownLayout layout;
        Method StringNew;
        Method SetupCharges;
        Method GameObjectTransform;
        Method FindTransform;
        Method ComponentByType;
        Method ComponentByName;
        Method SetMaskFill;
        Method ConcatStrings;
        Method SetColor;
        Method SetMaterial;
        Method BindTeam;
        Method UpdateTeam;
        Method SetupRow;
        Method UpdateRow;
        Method DisableRow;
        Method DestroyRow;
        Method ResolveSkill;
        Method DecodeFloat;
        Method DecodeInt;
        Method CloneText;
        Method DestroyObject;
        Method GetTransform;
        Method GetGameObject;
        Method GetEnabled;
        Method GetActiveInHierarchy;
        Method SetEnabled;
        Method GetRect;
        Method SetPosition;
        Method SetAnchoredPosition3D;
        Method TransformPoint;
        Method InverseTransformPoint;
        Method SetScale;
        Method SetSize;
        Method SetAnchorMin;
        Method SetAnchorMax;
        Method SetPivot;
        Method SetText;
        Method SetAlignment;
        Method SetRaycast;
        Method SetActive;
        Method IsEnergySkillButtonActive;
        Method GetCanvasGroupAlpha;
        Method GetBurstEnergy;
        Method GetChildComponents;
        Method GetBaseType;
        Method SetAsLastSibling;
        Method GetImageDrawingDimensions;
        Method GetIconSprite;
        Method SetIconSprite;
        Method SetMaskReverse;
        Method LocalToWorldMatrix;
        Method WorldToLocalMatrix;
        Method SkillSpriteLoaded;
    };

    // Match the executable name and PE fingerprint, then verify all native
    // entries before installing any hooks or reading managed fields.
    // 7.3 CN dump and the matching YuanShen.exe, including Unity icalls.
    inline constexpr SkillCooldownProfile SkillCooldownCN73{
        "CN 7.3", L"YuanShen.exe", 0x6B0FE040, 0x164BE000, 0x59A9A80, 0x570A3B0,
        {0x4C8, 0x2A0, 0x580, 0x5715090, 0xD0, 0x18, 0x40, 0x84, 0x140, 0x10, 0x258, 0x7B0, 0x528, 0x5697A18},
        {0x14C13930, "48 85 C9 0F 85 D7 FC 87 EB 31 C0 C3 0F 1F 40 00 55 41 57 41 56 41 54 56 57 53 48 83 EC 70 48 8D"}, // StringNew
        {0xE2FB4F0, "41 57 41 56 56 57 55 53 48 83 EC 28 80 3D CD 47 3D F7 01 0F 84 22 02 00 00 48 8B 81 D8 00 00 00"}, // SetupCharges
        {0x4D3860, "40 53 48 83 EC 20 48 8B D9 48 85 C9 0F 84 85 00 00 00 E8 99 93 FF FF 48 85 C0 74 7B 48 8B 40 40"}, // GameObjectTransform
        {0x4CF520, "48 89 5C 24 18 57 48 83 EC 50 48 8B D9 48 89 54 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 DF 95 B6"}, // FindTransform
        {0x4D4050, "40 53 48 83 EC 20 48 8B DA E8 B2 8B FF FF 48 85 C0 74 1F 48 8B 50 40 48 85 D2 74 16 4C 8B C3 48"}, // ComponentByType
        {0x4CABC0, "40 53 48 83 EC 50 48 8B D9 48 89 54 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 43 DF B6 00 48 85 DB"}, // ComponentByName
        {0x151CAB60, "56 57 53 48 83 EC 50 0F 29 7C 24 40 0F 29 74 24 30 48 8B 05 48 A4 60 F0 48 8B 40 10 48 8B 00 0F"}, // SetMaskFill
        {0x14A9E750, "55 41 57 41 56 41 54 56 57 53 48 83 EC 30 48 8D 6C 24 30 48 C7 45 F8 FE FF FF FF 48 89 D6 48 85"}, // ConcatStrings
        {0x151A8470, "56 57 48 83 EC 48 0F 10 02 F3 0F 10 49 24 0F 2E C8 75 3F 7A 3D F3 0F 10 49 28 F3 0F 16 D0 0F 2E"}, // SetColor
        {0x151A8D80, "48 83 EC 28 48 8B 41 18 49 89 D0 49 09 C0 74 11 48 85 D2 75 11 48 85 C0 74 36 48 83 78 10 00 75"}, // SetMaterial
        {0x100CC2D0, "41 57 41 56 41 54 56 57 55 53 48 83 EC 40 4C 89 CF 44 89 C5 48 89 D6 48 89 CB 44 8A B4 24 A8 00"}, // BindTeam
        {0x100B1EF0, "56 57 48 83 EC 28 48 89 CE 80 3D E7 12 5F F5 01 0F 84 60 02 00 00 80 3D 3B 39 5C F5 01 0F 84 7F"}, // UpdateTeam
        {0xBF55C50, "56 57 53 48 83 EC 20 49 89 D0 48 89 CE 80 3D 03 77 73 F9 01 0F 84 EA 00 00 00 4C 89 86 78 01 00"}, // SetupRow
        {0xBF583C0, "56 57 53 48 83 EC 70 44 0F 29 44 24 60 0F 29 7C 24 50 0F 29 74 24 40 48 89 CE 80 3D 9A 4F 73 F9"}, // UpdateRow
        {0xBF57560, "56 57 48 83 EC 28 48 89 CE 80 3D 00 5E 73 F9 01 74 74 80 3D 08 5E 73 F9 01 0F 84 93 00 00 00 48"}, // DisableRow
        {0xBF5A350, "56 57 48 83 EC 28 48 89 CE 80 3D 22 30 73 F9 01 74 5D 48 8B 46 48 48 85 C0 74 35 48 83 78 10 00"}, // DestroyRow
        {0xFC014A0, "56 57 48 83 EC 28 80 3D 73 3C E1 F5 00 74 40 48 C7 44 24 20 00 00 00 00 80 3D 3B 65 A9 F5 01 74"}, // ResolveSkill
        {0x8C7D980, "56 48 83 EC 30 48 89 C8 48 8B 09 48 85 C9 0F 84 01 03 00 00 31 D2 89 54 24 20 89 54 24 2C 89 54"}, // DecodeFloat
        {0xACDEFE0, "56 48 83 EC 30 48 89 C8 48 8B 09 48 85 C9 0F 84 16 03 00 00 31 D2 89 54 24 20 89 54 24 2C 89 54"}, // DecodeInt
        {0x150E5740, "56 57 48 83 EC 28 48 85 D2 74 17 48 83 7A 10 00 74 10 48 85 C9 74 17 48 83 C4 28 5F 5E E9 2E E5"}, // CloneText
        {0x150E5130, "0F 57 C9 E9 D8 3A 3E EB 0F 1F 84 00 00 00 00 00 E9 EB BE ED EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // DestroyObject
        {0x150ED6D0, "E9 8B 8F 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 7B 8F 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetTransform
        {0x150ED6F0, "E9 CB 68 3E EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 EB 23 EE EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetGameObject
        {0x150C37F0, "E9 5B 30 41 EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 DB 22 41 EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetEnabled
        {0x150D0910, "E9 4B 51 40 EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 7B 2E 40 EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetActiveInHierarchy
        {0x150C3800, "E9 DB 22 41 EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 0B 30 41 EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetEnabled
        {0x150E5930, "56 48 83 EC 20 48 89 CE 0F 57 C0 0F 11 01 48 89 D1 48 89 F2 E8 67 8F 3E EB 48 89 F0 48 83 C4 20"}, // GetRect
        {0x150E8170, "E9 6B E8 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 5B E8 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetPosition
        {0x150E5B30, "56 57 53 48 83 EC 40 48 89 D6 48 89 CF 48 8B 02 48 8D 5C 24 20 48 89 03 48 89 DA E8 10 9B 3E EB"}, // SetAnchoredPosition3D
        {0x150E9E00, "56 48 83 EC 20 48 89 CE C7 41 08 00 00 00 00 48 C7 01 00 00 00 00 48 89 D1 4C 89 C2 49 89 F0 E8"}, // TransformPoint
        {0x150E9EE0, "56 48 83 EC 20 48 89 CE C7 41 08 00 00 00 00 48 C7 01 00 00 00 00 48 89 D1 4C 89 C2 49 89 F0 E8"}, // InverseTransformPoint
        {0x150E8D90, "E9 EB 59 3E EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 DB 59 3E EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetScale
        {0x150E5C30, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 3C 9B 3E EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetSize
        {0x150E59B0, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 FC 99 3E EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetAnchorMin
        {0x150E5A20, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 CC 98 3E EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetAnchorMax
        {0x150E5CA0, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 4C B1 3E EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetPivot
        {0xE52B970, "56 57 53 48 83 EC 20 48 8D B9 18 01 00 00 48 85 D2 74 58 83 7A 10 00 48 8B 81 18 01 00 00 74 52"}, // SetText
        {0xE52B940, "39 91 F0 00 00 00 75 01 C3 89 91 F0 00 00 00 E9 4C E4 FF FF 66 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetAlignment
        {0x151A85C0, "88 51 34 C3 66 66 66 2E 0F 1F 84 00 00 00 00 00 8A 41 50 C3 66 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetRaycast
        {0x4C95C0, "48 89 5C 24 08 57 48 83 EC 20 0F B6 FA 48 8B D9 48 85 C9 74 22 E8 36 36 00 00 48 85 C0 74 18 40"}, // SetActive
        {0xBF54F70, "56 48 83 EC 20 48 89 CA 80 3D DE 83 73 F9 01 74 62 48 8B 72 50 48 85 F6 74 42 48 83 7E 10 00 74"}, // IsEnergySkillButtonActive
        {0x4CE250, "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 15 E8 AD E9 FF FF 48 85 C0 74 0B F3 0F 10 40 50 48 83 C4"}, // GetCanvasGroupAlpha
        {0xFC0A930, "56 48 83 EC 60 0F 29 74 24 50 48 89 CE 80 3D D4 D0 A8 F5 01 0F 84 84 00 00 00 48 8B 86 40 01 00"}, // GetBurstEnergy
        {0x150D0780, "48 83 EC 38 44 88 44 24 20 48 C7 44 24 30 00 00 00 00 C6 44 24 28 00 45 31 C0 41 B1 01 E8 5E 8F"}, // GetChildComponents
        {0x150E2380, "E9 AB 0B F7 EA 66 66 2E 0F 1F 84 00 00 00 00 00 E9 BB 73 F7 EC 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetBaseType
        {0x4CFB40, "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 1F E8 BD D0 FF FF 48 85 C0 74 15 41 B0 01 BA FF FF FF 7F"}, // SetAsLastSibling
        {0x151C1AC0, "41 57 41 56 41 54 56 57 53 48 81 EC C8 00 00 00 44 0F 29 B4 24 B0 00 00 00 44 0F 29 AC 24 A0 00"}, // GetImageDrawingDimensions
        {0x151C10D0, "48 8B 81 E8 00 00 00 48 85 C0 74 1B 48 8D 91 E8 00 00 00 48 81 C1 E0 00 00 00 48 83 78 10 00 48"}, // GetIconSprite
        {0x151C1130, "56 57 48 83 EC 28 48 89 CE 48 8B 89 E8 00 00 00 48 89 D0 48 09 C8 74 27 48 89 D7 48 85 C9 74 26"}, // SetIconSprite
        {0x151CAE30, "56 48 83 EC 20 48 89 CE 48 83 C1 69 45 31 C0 45 31 C9 E8 49 99 31 FB 84 C0 74 07 C6 86 30 01 00"}, // SetMaskReverse
        {0x150E8FB0, "E9 6B 57 3E EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 BB 6B 3E EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // LocalToWorldMatrix
        {0x150E8FA0, "E9 8B 5D 3E EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 6B 57 3E EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // WorldToLocalMatrix
        {0xB289290, "56 57 48 83 EC 28 48 89 D6 48 89 CF 80 3D 79 F1 40 FA 01 74 7C 48 85 FF 74 6F 48 83 7F 10 00 74"}, // SkillSpriteLoaded
    };

    // International 7.3.0, verified against GenshinImpact.exe.
    inline constexpr SkillCooldownProfile SkillCooldownOS73{
        "OS 7.3", L"GenshinImpact.exe", 0x6B0FEFC5, 0x164CB000, 0x59A3B58, 0x57039D8,
        {0x5F0, 0x2C0, 0x578, 0x570FC10, 0xD0, 0x10, 0x74, 0x5C, 0x168, 0x38, 0x148, 0x280, 0x560, 0x564B3FF},
        {0x14C230A0, "48 85 C9 0F 85 A7 85 86 EB 31 C0 C3 0F 1F 40 00 55 41 57 41 56 41 54 56 57 53 48 83 EC 70 48 8D"}, // StringNew
        {0xE2F2A30, "41 57 41 56 56 57 55 53 48 83 EC 28 80 3D 72 84 38 F7 01 0F 84 15 02 00 00 48 8B 81 D8 00 00 00"}, // SetupCharges
        {0x4D1090, "40 53 48 83 EC 20 48 8B D9 48 85 C9 0F 84 85 00 00 00 E8 69 38 FF FF 48 85 C0 74 7B 48 8B 40 40"}, // GameObjectTransform
        {0x4C7220, "48 89 5C 24 18 57 48 83 EC 50 48 8B D9 48 89 54 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 1F 97 B6"}, // FindTransform
        {0x4CAE30, "40 53 48 83 EC 20 48 8B DA E8 D2 9A FF FF 48 85 C0 74 1F 48 8B 50 40 48 85 D2 74 16 4C 8B C3 48"}, // ComponentByType
        {0x4C2890, "40 53 48 83 EC 50 48 8B D9 48 89 54 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 B3 E0 B6 00 48 85 DB"}, // ComponentByName
        {0x151D7DA0, "56 57 53 48 83 EC 50 0F 29 7C 24 40 0F 29 74 24 30 48 8B 05 60 5D 5F F0 48 8B 40 40 48 8B 00 0F"}, // SetMaskFill
        {0x14AAE4D0, "55 41 57 41 56 41 54 56 57 53 48 83 EC 30 48 8D 6C 24 30 48 C7 45 F8 FE FF FF FF 48 89 D6 48 85"}, // ConcatStrings
        {0x151B56A0, "56 57 48 83 EC 48 0F 10 02 F3 0F 10 49 24 0F 2E C8 75 3F 7A 3D F3 0F 10 49 28 F3 0F 16 D0 0F 2E"}, // SetColor
        {0x151B5FB0, "48 83 EC 28 48 8B 41 18 49 89 D0 49 09 C0 74 11 48 85 D2 75 11 48 85 C0 74 36 48 83 78 10 00 75"}, // SetMaterial
        {0x100EA460, "41 57 41 56 41 54 56 57 55 53 48 83 EC 40 4C 89 CF 44 89 C5 48 89 D6 48 89 CB 44 8A B4 24 A8 00"}, // BindTeam
        {0x100E9DC0, "56 57 48 83 EC 28 48 89 CE 80 3D EB 1F 58 F5 01 0F 84 60 02 00 00 80 3D 41 F9 5D F5 01 0F 84 7F"}, // UpdateTeam
        {0xBF4FC90, "56 57 53 48 83 EC 20 49 89 D0 48 89 CE 80 3D 42 B2 77 F9 01 0F 84 EA 00 00 00 4C 89 86 78 01 00"}, // SetupRow
        {0xBF4E470, "56 57 53 48 83 EC 70 44 0F 29 44 24 60 0F 29 7C 24 50 0F 29 74 24 40 48 89 CE 80 3D 4E CA 77 F9"}, // UpdateRow
        {0xBF4CB10, "56 57 48 83 EC 28 48 89 CE 80 3D AB E3 77 F9 01 74 71 80 3D DB E3 77 F9 01 0F 84 90 00 00 00 48"}, // DisableRow
        {0xBF4D390, "56 57 48 83 EC 28 48 89 CE 80 3D 31 DB 77 F9 01 74 5D 48 8B 46 48 48 85 C0 74 35 48 83 78 10 00"}, // DestroyRow
        {0xFBF9B40, "56 57 48 83 EC 28 80 3D BE 48 E1 F5 00 74 40 48 C7 44 24 20 00 00 00 00 80 3D 03 19 A5 F5 01 74"}, // ResolveSkill
        {0x8C7DBF0, "56 48 83 EC 30 48 89 C8 48 8B 09 48 85 C9 0F 84 01 03 00 00 31 D2 89 54 24 20 89 54 24 2C 89 54"}, // DecodeFloat
        {0xACD8230, "56 48 83 EC 30 48 89 C8 48 8B 09 48 85 C9 0F 84 16 03 00 00 31 D2 89 54 24 20 89 54 24 2C 89 54"}, // DecodeInt
        {0x150F2C60, "56 57 48 83 EC 28 48 85 D2 74 17 48 83 7A 10 00 74 10 48 85 C9 74 17 48 83 C4 28 5F 5E E9 EE 7D"}, // CloneText
        {0x150F2650, "0F 57 C9 E9 98 E3 3C EB 0F 1F 84 00 00 00 00 00 E9 0B 68 EC EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // DestroyObject
        {0x150FABB0, "E9 EB 39 3C EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 DB 39 3C EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetTransform
        {0x150FABD0, "E9 CB 01 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 4B CD EC EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetGameObject
        {0x150D0D90, "E9 4B 14 40 EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 5B 07 40 EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetEnabled
        {0x150DDE90, "E9 EB 35 3F EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 2B 31 3F EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetActiveInHierarchy
        {0x150D0DA0, "E9 5B 07 40 EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 FB 13 40 EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetEnabled
        {0x150F2E50, "56 48 83 EC 20 48 89 CE 0F 57 C0 0F 11 01 48 89 D1 48 89 F2 E8 47 37 3D EB 48 89 F0 48 83 C4 20"}, // GetRect
        {0x150F5690, "E9 8B 92 3C EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 7B 92 3C EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetPosition
        {0x150F3050, "56 57 53 48 83 EC 40 48 89 D6 48 89 CF 48 8B 02 48 8D 5C 24 20 48 89 03 48 89 DA E8 F0 42 3D EB"}, // SetAnchoredPosition3D
        {0x150F7320, "56 48 83 EC 20 48 89 CE C7 41 08 00 00 00 00 48 C7 01 00 00 00 00 48 89 D1 4C 89 C2 49 89 F0 E8"}, // TransformPoint
        {0x150F7400, "56 48 83 EC 20 48 89 CE C7 41 08 00 00 00 00 48 C7 01 00 00 00 00 48 89 D1 4C 89 C2 49 89 F0 E8"}, // InverseTransformPoint
        {0x150F62B0, "E9 CB 01 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 BB 01 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetScale
        {0x150F3150, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 1C 43 3D EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetSize
        {0x150F2ED0, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 7C 42 3D EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetAnchorMin
        {0x150F2F40, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 4C 41 3D EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetAnchorMax
        {0x150F31C0, "48 83 EC 28 48 8D 44 24 20 48 89 10 48 89 C2 E8 5C 59 3D EB 90 48 83 C4 28 C3 66 0F 1F 44 00 00"}, // SetPivot
        {0xE523A50, "56 57 53 48 83 EC 20 48 8D B9 18 01 00 00 48 85 D2 74 58 83 7A 10 00 48 8B 81 18 01 00 00 74 52"}, // SetText
        {0xE523A30, "39 91 E8 00 00 00 75 01 C3 89 91 E8 00 00 00 E9 DC E7 FF FF 66 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetAlignment
        {0x151B57F0, "88 51 34 C3 66 66 66 2E 0F 1F 84 00 00 00 00 00 8A 41 50 C3 66 66 66 2E 0F 1F 84 00 00 00 00 00"}, // SetRaycast
        {0x4C12D0, "48 89 5C 24 08 57 48 83 EC 20 0F B6 FA 48 8B D9 48 85 C9 74 22 E8 26 36 00 00 48 85 C0 74 18 40"}, // SetActive
        {0xBF50BC0, "56 48 83 EC 20 48 89 CA 80 3D 1E A3 77 F9 01 74 62 48 8B 72 50 48 85 F6 74 42 48 83 7E 10 00 74"}, // IsEnergySkillButtonActive
        {0x4C5F50, "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 15 E8 AD E9 FF FF 48 85 C0 74 0B F3 0F 10 40 50 48 83 C4"}, // GetCanvasGroupAlpha
        {0xFBEDE60, "56 48 83 EC 60 0F 29 74 24 50 48 89 CE 80 3D 8B D5 A5 F5 01 0F 84 84 00 00 00 48 8B 86 68 01 00"}, // GetBurstEnergy
        {0x150DDD00, "48 83 EC 38 44 88 44 24 20 48 C7 44 24 30 00 00 00 00 C6 44 24 28 00 45 31 C0 41 B1 01 E8 EE 36"}, // GetChildComponents
        {0x150EF8C0, "E9 DB 38 F6 EA 66 66 2E 0F 1F 84 00 00 00 00 00 E9 5B 0E F6 EC 66 66 2E 0F 1F 84 00 00 00 00 00"}, // GetBaseType
        {0x4C7840, "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 1F E8 BD D0 FF FF 48 85 C0 74 15 41 B0 01 BA FF FF FF 7F"}, // SetAsLastSibling
        {0x151CED00, "41 57 41 56 41 54 56 57 53 48 81 EC C8 00 00 00 44 0F 29 B4 24 B0 00 00 00 44 0F 29 AC 24 A0 00"}, // GetImageDrawingDimensions
        {0x151CE310, "48 8B 81 E8 00 00 00 48 85 C0 74 1B 48 8D 91 E8 00 00 00 48 81 C1 E0 00 00 00 48 83 78 10 00 48"}, // GetIconSprite
        {0x151CE370, "56 57 48 83 EC 28 48 89 CE 48 8B 89 E8 00 00 00 48 89 D0 48 09 C8 74 27 48 89 D7 48 85 C9 74 26"}, // SetIconSprite
        {0x151D8070, "56 48 83 EC 20 48 89 CE 48 83 C1 69 45 31 C0 45 31 C9 E8 39 D9 2F FB 84 C0 74 07 C6 86 30 01 00"}, // SetMaskReverse
        {0x150F64D0, "E9 4B FF 3C EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 9B 13 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // LocalToWorldMatrix
        {0x150F64C0, "E9 6B 05 3D EB 66 66 2E 0F 1F 84 00 00 00 00 00 E9 4B FF 3C EB 66 66 2E 0F 1F 84 00 00 00 00 00"}, // WorldToLocalMatrix
        {0xB282460, "56 57 48 83 EC 28 48 89 D6 48 89 CF 80 3D F0 17 3C FA 01 74 7C 48 85 FF 74 6F 48 83 7F 10 00 74"}, // SkillSpriteLoaded
    };

    inline constexpr const SkillCooldownProfile* SkillCooldownProfiles[]{
        &SkillCooldownCN73, &SkillCooldownOS73
    };
}
