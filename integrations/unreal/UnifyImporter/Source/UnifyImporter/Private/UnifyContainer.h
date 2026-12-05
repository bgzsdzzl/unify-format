// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: MIT
#pragma once
#include "CoreMinimal.h"
#include "Misc/FileHelper.h"

extern "C" {
#include "LzmaLib.h"
}

/** Minimal UNIFY v1 container reader, shared by the factory and blueprint library. */
namespace UnifyContainer
{
    // UNIFY 0.2/0.2.1 Skinning v2 additive section id (kSectionSkinning).
    static constexpr uint16 kSectionSkinning = 7;
    // Per-section compression ids (matches unify::kCompressionLZMA).
    static constexpr uint16 kCompressionLZMA = 1;
    // `SkinningMode` (matches unify::SkinningMode)
    enum class ESkinningMode : uint8 { LBS = 0, DQS = 1 };
    // `WeightFormat` (matches unify::WeightFormat)
    enum class EWeightFormat : uint8 { Float32 = 0, UInt16 = 1 };

    struct FSkinningInfluence { uint16 Joint; float Weight; };

    /** Parsed `kSectionSkinning=7` (serialized unify::SkinningV2). */
    struct FSkinningV2
    {
        ESkinningMode Mode = ESkinningMode::LBS;
        EWeightFormat WeightFormat = EWeightFormat::Float32;
        uint32 MaxInfluences = 4;
        uint32 JointCount = 0;
        TArray<uint32> VertexOffsets;
        TArray<FSkinningInfluence> Influences;
        bool bOk = false;
    };

    /** Read raw (uncompressed) SkinningV2 blob; returns bOk=false if absent/invalid. */
    static FSkinningV2 ParseSkinningV2(const TArray<uint8>* Data)
    {
        FSkinningV2 S;
        if (!Data || Data->Num() < 14) return S;
        const uint8* P = Data->GetData(); int32 N = Data->Num(); int32 Off = 0;
        if (Rd16(P + Off) != 0x4B53) return S; Off += 2;
        S.Mode = ESkinningMode(P[Off++]); S.WeightFormat = EWeightFormat(P[Off++]);
        S.MaxInfluences = Rd32(P + Off); Off += 4; S.JointCount = Rd32(P + Off); Off += 4;
        uint32 NVO = Rd32(P + Off); Off += 4;
        if (Off + int64(NVO) * 4 + 4 > N) return S;
        S.VertexOffsets.SetNum(NVO);
        for (uint32 i = 0; i < NVO; ++i) { S.VertexOffsets[i] = Rd32(P + Off); Off += 4; }
        uint32 NInf = Rd32(P + Off); Off += 4;
        uint32 VCount = NVO ? NVO - 1 : 0;
        for (uint32 v = 0; v < VCount; ++v)
        {
            uint32 A = S.VertexOffsets[v], C = S.VertexOffsets[v + 1], Cnt = C - A;
            if (Off + int64(Cnt) * 2 > N) return S;
            TArray<uint16> Joints; Joints.SetNum(Cnt);
            for (uint32 i = 0; i < Cnt; ++i) { Joints[i] = Rd16(P + Off); Off += 2; }
            if (S.WeightFormat == EWeightFormat::UInt16)
            {
                if (Off + int64(Cnt) * 2 > N) return S;
                float Sum = 0.0f;
                int32 Base = S.Influences.Num();
                for (uint32 i = 0; i < Cnt; ++i) { float w = float(Rd16(P + Off)) / 65535.0f; Off += 2; S.Influences.Add({ Joints[i], w }); Sum += w; }
                if (Sum > 0.0f) for (uint32 i = 0; i < Cnt; ++i) S.Influences[Base + i].Weight /= Sum;
            }
            else
            {
                if (Off + int64(Cnt) * 4 > N) return S;
                for (uint32 i = 0; i < Cnt; ++i)
                {
                    float w; FMemory::Memcpy(&w, P + Off, 4); Off += 4;
                    S.Influences.Add({ Joints[i], w });
                }
            }
        }
        (void)NInf;
        S.bOk = true; return S;
    }
    static uint32 Rd32(const uint8* P)
    {
        return uint32(P[0]) | (uint32(P[1]) << 8) | (uint32(P[2]) << 16) | (uint32(P[3]) << 24);
    }

    static uint16 Rd16(const uint8* P)
    {
        return uint16(P[0]) | uint16(uint16(P[1]) << 8);
    }

    static uint32 Crc32(const uint8* Data, int32 Len)
    {
        static uint32 Table[256];
        static bool bReady = false;
        if (!bReady)
        {
            for (uint32 i = 0; i < 256; ++i)
            {
                uint32 C = i;
                for (int k = 0; k < 8; ++k)
                    C = (C & 1) ? (0xEDB88320u ^ (C >> 1)) : (C >> 1);
                Table[i] = C;
            }
            bReady = true;
        }
        uint32 C = 0xFFFFFFFFu;
        for (int32 i = 0; i < Len; ++i)
            C = Table[(C ^ Data[i]) & 0xFF] ^ (C >> 8);
        return C ^ 0xFFFFFFFFu;
    }

    struct FParsed
    {
        TMap<uint16, TArray<uint8>> Sections;
        FString Error;
        bool bOk = false;
    };

    static FParsed Parse(const FString& Path)
    {
        FParsed Result;
        TArray<uint8> Buf;
        if (!FFileHelper::LoadFileToArray(Buf, *Path))
        {
            Result.Error = TEXT("cannot read file");
            return Result;
        }
        if (Buf.Num() < 20)
        {
            Result.Error = TEXT("file too small");
            return Result;
        }

        static const uint8 Magic[8] = { 'U','N','I','F','Y','\r','\n',0x1A };
        for (int i = 0; i < 8; ++i)
        {
            if (Buf[i] != Magic[i]) { Result.Error = TEXT("bad magic"); return Result; }
        }
        if (Rd16(Buf.GetData() + 8) != 1)
        {
            Result.Error = TEXT("unsupported version");
            return Result;
        }

        uint32 Count = Rd32(Buf.GetData() + 12);
        int64 TableEnd = 16 + int64(20) * Count;
        if (Count > 65535 || TableEnd + 4 > Buf.Num())
        {
            Result.Error = TEXT("bad section table");
            return Result;
        }
        if (Crc32(Buf.GetData(), Buf.Num() - 4) != Rd32(Buf.GetData() + Buf.Num() - 4))
        {
            Result.Error = TEXT("file CRC mismatch");
            return Result;
        }

        for (uint32 i = 0; i < Count; ++i)
        {
            const uint8* P = Buf.GetData() + 16 + int64(i) * 20;
            uint16 Id = Rd16(P);
            uint16 Comp = Rd16(P + 2);   // 0=raw, 1=LZMA (kCompressionLZMA)
            uint32 Off = Rd32(P + 4);
            uint32 Size = Rd32(P + 8);
            uint32 Crc = Rd32(P + 12);
            if (int64(Off) + Size > Buf.Num() - 4)
            {
                Result.Error = TEXT("section out of range");
                return Result;
            }
            TArray<uint8> Data;
            if (Comp == kCompressionLZMA)
            {
                // packed = u32 origLen + LZMA_PROPS_SIZE(5) props + stream
                if (Size < 4 + 5) { Result.Error = TEXT("bad compressed section"); return Result; }
                const uint8* Q = Buf.GetData() + Off;
                uint32 Orig = Rd32(Q);
                Data.SetNumUninitialized(Orig);
                size_t DestLen = Orig;
                size_t SrcLen = Size - 4 - 5;
                int RC = LzmaUncompress(Data.GetData(), &DestLen, Q + 4 + 5, &SrcLen, Q + 4, 5);
                if (RC != SZ_OK || DestLen != Orig) { Result.Error = TEXT("section LZMA decompression failed"); return Result; }
            }
            else
            {
                Data.SetNumUninitialized(Size);
                FMemory::Memcpy(Data.GetData(), Buf.GetData() + Off, Size);
            }
            // section CRC32 is computed on the UNCOMPRESSED data
            if (Crc32(Data.GetData(), Data.Num()) != Crc)
            {
                Result.Error = TEXT("section CRC mismatch");
                return Result;
            }
            Result.Sections.Add(Id, MoveTemp(Data));
        }
        Result.bOk = true;
        return Result;
    }

    static FString ToString(const TArray<uint8>& Data)
    {
        TArray<char> Nulled;
        Nulled.SetNum(Data.Num() + 1);
        FMemory::Memcpy(Nulled.GetData(), Data.GetData(), Data.Num());
        Nulled[Data.Num()] = 0;
        return FString(UTF8_TO_TCHAR(Nulled.GetData()));
    }

    static FString ReadStr(const uint8* P, int32& Off, bool& bOk)
    {
        uint32 N = Rd32(P + Off);
        Off += 4;
        if (N > 1024 * 1024) { bOk = false; return FString(); }
        TArray<char> Nulled;
        Nulled.SetNum(N + 1);
        FMemory::Memcpy(Nulled.GetData(), P + Off, N);
        Nulled[N] = 0;
        Off += int32(N);
        return FString(UTF8_TO_TCHAR(Nulled.GetData()));
    }
}
