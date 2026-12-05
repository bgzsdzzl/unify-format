// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "CoreMinimal.h"
#include "Misc/FileHelper.h"

/** Minimal UNIFY v1 container reader, shared by the factory and blueprint library. */
namespace UnifyContainer
{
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
            uint32 Off = Rd32(P + 4);
            uint32 Size = Rd32(P + 8);
            uint32 Crc = Rd32(P + 12);
            if (int64(Off) + Size > Buf.Num() - 4)
            {
                Result.Error = TEXT("section out of range");
                return Result;
            }
            if (Crc32(Buf.GetData() + Off, Size) != Crc)
            {
                Result.Error = TEXT("section CRC mismatch");
                return Result;
            }
            TArray<uint8> Data;
            Data.SetNumUninitialized(Size);
            FMemory::Memcpy(Data.GetData(), Buf.GetData() + Off, Size);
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
