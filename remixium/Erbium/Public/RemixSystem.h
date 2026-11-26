#pragma once

#include <string>
#include <vector>

// What the dashboard says about this PC: where players can reach it, and what the server costs it.
namespace RemixSystem
{
    struct FAddress
    {
        std::string Label;
        std::string Ip;
    };

    /** This PC first, then its Remix network, Radmin and local addresses: never the virtual adapters of other programs */
    std::vector<FAddress> ListAddresses();

    /** Whether [Address], "ip" or "ip:port" as the server saw a player, is this PC: the host can join through their Radmin address */
    bool IsThisPcAddress(const std::string& Address);

    /** Whether a cheat command, in lower case, gives nothing in a fight: anyone can use those, whatever the host chose */
    bool IsFreeCheatCommand(const std::string& Command);

    /**
     * The object path of every Battle Royale weapon and item in the containers of this build, loaded or not: the names
     * come from the directory index of its .utoc files. [PaksFolder] empty: the folder of the game this process runs.
     * Slow: not on the game thread. Leaves out what comes from a content pack, which may need what this build lacks.
     */
    std::vector<std::string> ListWeaponPaths(const std::wstring& PaksFolder = L"");

    /** The memory this process uses, in MB */
    double MemoryUsedMb();

    /** The share of the whole CPU this process used since the last call, from 0 to 100 */
    double CpuPercent();
}
