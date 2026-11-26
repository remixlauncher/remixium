#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <cstdint>
#include <ctime>
#include <string>
#pragma comment(lib, "bcrypt.lib")

// Remixium only starts in a game the Remix launcher started: the launcher gives the game the time it started it, signed
// with a key both have (common/lib/src/util/remix_launch.dart). It stops whoever just copies the DLL, not someone
// determined: the key is inside this file once compiled.
namespace RemixLock
{
    enum class Verdict { Allowed, Missing, Malformed, Forged, Expired };

    inline constexpr const wchar_t* EnvironmentName = L"REMIX_LAUNCH";

    // The DLL is injected once the game has logged in: that can take a while, never hours
    inline constexpr int64_t MaxAgeSeconds = 2 * 60 * 60;
    inline constexpr int64_t MaxAheadSeconds = 5 * 60;

    inline constexpr unsigned char MaskedKey[32] = {
        0x1b, 0x63, 0x31, 0x92, 0xa0, 0x5b, 0x17, 0x20,
        0xc0, 0x3c, 0xc5, 0x55, 0xfd, 0xf3, 0x75, 0x78,
        0x93, 0x94, 0xc6, 0xa2, 0xd5, 0xcc, 0xd6, 0x63,
        0xf5, 0xf3, 0x02, 0x1a, 0x5c, 0x29, 0x26, 0xa9
    };

    inline bool Sign(const std::string& Message, unsigned char (&Out)[32])
    {
        unsigned char Key[sizeof(MaskedKey)];
        for (size_t i = 0; i < sizeof(Key); i++)
            Key[i] = MaskedKey[i] ^ static_cast<unsigned char>(i * 37 + 0x5A);

        BCRYPT_ALG_HANDLE Algorithm = nullptr;
        if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&Algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
            return false;

        BCRYPT_HASH_HANDLE Hash = nullptr;
        bool bSigned = BCRYPT_SUCCESS(BCryptCreateHash(Algorithm, &Hash, nullptr, 0, Key, sizeof(Key), 0));
        if (bSigned)
        {
            bSigned = BCRYPT_SUCCESS(BCryptHashData(Hash, reinterpret_cast<PUCHAR>(const_cast<char*>(Message.data())), static_cast<ULONG>(Message.size()), 0)) &&
                BCRYPT_SUCCESS(BCryptFinishHash(Hash, Out, sizeof(Out), 0));
            BCryptDestroyHash(Hash);
        }
        BCryptCloseAlgorithmProvider(Algorithm, 0);
        return bSigned;
    }

    // "<seconds>.<64 hex digits>"
    inline Verdict Check(const std::string& Token, int64_t Now)
    {
        if (Token.empty())
            return Verdict::Missing;

        const size_t Dot = Token.find('.');
        if (Dot == std::string::npos || Dot == 0 || Dot > 18 || Token.size() != Dot + 1 + 64)
            return Verdict::Malformed;

        int64_t When = 0;
        for (size_t i = 0; i < Dot; i++)
        {
            if (Token[i] < '0' || Token[i] > '9')
                return Verdict::Malformed;
            When = When * 10 + (Token[i] - '0');
        }

        unsigned char Expected[32];
        if (!Sign("remix-launch:" + Token.substr(0, Dot), Expected))
            return Verdict::Forged;

        // Every digit is compared: no early way out
        static constexpr char Digits[] = "0123456789abcdef";
        unsigned char Difference = 0;
        for (size_t i = 0; i < 32; i++)
        {
            Difference |= static_cast<unsigned char>(Token[Dot + 1 + i * 2] ^ Digits[Expected[i] >> 4]);
            Difference |= static_cast<unsigned char>(Token[Dot + 2 + i * 2] ^ Digits[Expected[i] & 15]);
        }
        if (Difference != 0)
            return Verdict::Forged;

        if (Now - When > MaxAgeSeconds || When - Now > MaxAheadSeconds)
            return Verdict::Expired;

        return Verdict::Allowed;
    }

    inline Verdict CheckThisGame()
    {
        char Token[128] = {};
        const DWORD Length = GetEnvironmentVariableA("REMIX_LAUNCH", Token, sizeof(Token));
        if (Length == 0 || Length >= sizeof(Token))
            return Verdict::Missing;
        return Check(std::string(Token, Length), static_cast<int64_t>(std::time(nullptr)));
    }
}
