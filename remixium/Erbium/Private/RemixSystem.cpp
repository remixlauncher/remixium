// No precompiled header here: winsock2.h has to come before Windows.h
#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>
#include <iphlpapi.h>
#include <psapi.h>
#include "../Public/RemixSystem.h"
#include <algorithm>
#include <cctype>
#include <unordered_set>

#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")

namespace RemixSystem
{
    static bool Contains(const wchar_t* Text, const wchar_t* Part)
    {
        return Text && wcsstr(Text, Part) != nullptr;
    }

    std::vector<FAddress> ListAddresses()
    {
        std::vector<FAddress> Network;
        std::vector<FAddress> Local;

        ULONG Size = 32 * 1024;
        std::vector<unsigned char> Buffer(Size);
        auto* Adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(Buffer.data());
        const ULONG Flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
        ULONG Result = GetAdaptersAddresses(AF_INET, Flags, nullptr, Adapters, &Size);
        if (Result == ERROR_BUFFER_OVERFLOW)
        {
            Buffer.resize(Size);
            Adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(Buffer.data());
            Result = GetAdaptersAddresses(AF_INET, Flags, nullptr, Adapters, &Size);
        }

        if (Result == NO_ERROR)
        {
            for (auto* Adapter = Adapters; Adapter; Adapter = Adapter->Next)
            {
                if (Adapter->OperStatus != IfOperStatusUp || Adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
                    continue;

                const wchar_t* Name = Adapter->Description;
                const wchar_t* Friendly = Adapter->FriendlyName;
                const bool ZeroTier = Contains(Name, L"ZeroTier") || Contains(Friendly, L"ZeroTier");
                const bool Radmin = Contains(Name, L"Radmin") || Contains(Friendly, L"Radmin");
                if (!ZeroTier && !Radmin && (Contains(Name, L"Virtual") || Contains(Name, L"VMware") || Contains(Name, L"Hyper-V") ||
                        Contains(Name, L"Bluetooth") || Contains(Friendly, L"vEthernet") || Contains(Friendly, L"WSL")))
                {
                    continue;
                }

                for (auto* Unicast = Adapter->FirstUnicastAddress; Unicast; Unicast = Unicast->Next)
                {
                    char Text[64]{};
                    auto* Ipv4 = reinterpret_cast<sockaddr_in*>(Unicast->Address.lpSockaddr);
                    if (!inet_ntop(AF_INET, &Ipv4->sin_addr, Text, sizeof(Text)) || strncmp(Text, "169.254.", 8) == 0)
                        continue;

                    if (ZeroTier)
                        Network.push_back({ "Remix network", Text });
                    else if (Radmin)
                        Network.push_back({ "Radmin", Text });
                    else
                        Local.push_back({ "Local network", Text });
                }
            }
        }

        std::vector<FAddress> All{ { "This PC", "127.0.0.1" } };
        All.insert(All.end(), Network.begin(), Network.end());
        All.insert(All.end(), Local.begin(), Local.end());
        return All;
    }

    bool IsThisPcAddress(const std::string& Address)
    {
        std::string Ip = Address;
        if (!Ip.empty() && Ip[0] == '[')
        {
            const size_t End = Ip.find(']');
            Ip = End == std::string::npos ? Ip.substr(1) : Ip.substr(1, End - 1);
        }
        else if (std::count(Ip.begin(), Ip.end(), ':') == 1)
        {
            Ip = Ip.substr(0, Ip.find(':'));
        }

        if (Ip.rfind("::ffff:", 0) == 0)
            Ip = Ip.substr(7);
        if (Ip == "::1" || Ip.rfind("127.", 0) == 0)
            return true;
        if (Ip.empty())
            return false;

        const auto Addresses = ListAddresses();
        return std::any_of(Addresses.begin(), Addresses.end(), [&](const FAddress& Item) { return Item.Ip == Ip; });
    }

    bool IsFreeCheatCommand(const std::string& Command)
    {
        // A list of what is free and not of what is not: a command added later stays with the host until someone looks at it
        static const std::unordered_set<std::string> kFree = {
            "help", "getloc", "a", "getlocation", "shortcmds", "shortcommands",
            "skin", "applycid", "applywrap", "wrap",
        };
        return kFree.contains(Command);
    }

    static bool ContainsNoCase(const std::string& Text, const char* Part)
    {
        return std::search(Text.begin(), Text.end(), Part, Part + strlen(Part), [](char Left, char Right)
        {
            return std::tolower(static_cast<unsigned char>(Left)) == std::tolower(static_cast<unsigned char>(Right));
        }) != Text.end();
    }

    /** "../../../FortniteGame/Content/Athena/WID_A.uasset" as "/Game/Athena/WID_A.WID_A", empty when it is not for Battle Royale */
    static std::string ToWeaponObjectPath(const std::string& File)
    {
        static const std::string kContent = "../../../FortniteGame/Content/";
        static const std::string kPlugins = "../../../FortniteGame/Plugins/GameFeatures/";

        std::string Package;
        if (File.rfind(kContent, 0) == 0)
        {
            Package = "/Game/" + File.substr(kContent.size());
            if (Package.rfind("/Game/Athena/", 0) != 0)
                return {};
        }
        else if (File.rfind(kPlugins, 0) == 0)
        {
            const std::string Rest = File.substr(kPlugins.size());
            const size_t Slash = Rest.find('/');
            if (Slash == std::string::npos)
                return {};
            const std::string Plugin = Rest.substr(0, Slash);
            if ((Plugin != "HighTower" && Plugin != "Mantis" && Plugin != "LowTower") || Rest.compare(Slash, 9, "/Content/") != 0)
                return {};
            Package = "/" + Plugin + "/" + Rest.substr(Slash + 9);
        }
        else
        {
            return {};
        }

        if (ContainsNoCase(Package, "Retrac") || ContainsNoCase(Package, "Harvest") || ContainsNoCase(Package, "Wrap"))
            return {};

        Package.resize(Package.size() - strlen(".uasset"));
        return Package + "." + Package.substr(Package.rfind('/') + 1);
    }

    /** What a little reader over the directory index needs: it stops at the end of the data instead of reading past it */
    struct FIndexReader
    {
        const unsigned char* Data;
        size_t Size;
        size_t At = 0;
        bool Failed = false;

        int ReadInt()
        {
            if (At + 4 > Size)
            {
                Failed = true;
                return 0;
            }
            int Value;
            memcpy(&Value, Data + At, 4);
            At += 4;
            return Value;
        }

        std::string ReadString()
        {
            const int Length = ReadInt();
            if (Length == 0 || Failed)
                return {};
            const size_t Bytes = Length > 0 ? static_cast<size_t>(Length) : static_cast<size_t>(-static_cast<long long>(Length)) * 2;
            if (At + Bytes > Size)
            {
                Failed = true;
                return {};
            }

            std::string Text;
            if (Length > 0)
            {
                Text.assign(reinterpret_cast<const char*>(Data + At), Bytes - 1);
            }
            else
            {
                for (size_t Index = 0; Index + 2 < Bytes; Index += 2)
                    Text.push_back(static_cast<char>(Data[At + Index]));
            }
            At += Bytes;
            return Text;
        }
    };

    static void ReadWeaponsOfContainer(const std::wstring& File, std::vector<std::string>& Found, std::unordered_set<std::string>& Known)
    {
        const HANDLE Handle = CreateFileW(File.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (Handle == INVALID_HANDLE_VALUE)
            return;

        const auto ReadAt = [&](unsigned long long Offset, void* Into, DWORD Bytes)
        {
            LARGE_INTEGER Position;
            Position.QuadPart = static_cast<LONGLONG>(Offset);
            DWORD Done = 0;
            return SetFilePointerEx(Handle, Position, nullptr, FILE_BEGIN) && ReadFile(Handle, Into, Bytes, &Done, nullptr) && Done == Bytes;
        };

        unsigned char Header[144];
        std::vector<unsigned char> Index;
        if (ReadAt(0, Header, sizeof(Header)))
        {
            const auto U32 = [&](size_t Offset)
            {
                unsigned int Value;
                memcpy(&Value, Header + Offset, 4);
                return Value;
            };
            const unsigned long long Entries = U32(24), Blocks = U32(28);
            const unsigned int DirectorySize = U32(48);
            const unsigned char Flags = Header[80];

            // Encrypted, or without an index: nothing to read without its key
            if (!(Flags & 2) && (Flags & 8) && DirectorySize > 0 && DirectorySize < 64 * 1024 * 1024)
            {
                unsigned long long At = U32(20) + Entries * 12 + Entries * 10 + Blocks * 12 + static_cast<unsigned long long>(U32(36)) * U32(40);
                bool Ready = true;
                if (Flags & 4)
                {
                    int Signature = 0;
                    Ready = ReadAt(At, &Signature, 4) && Signature >= 0;
                    At += 4 + static_cast<unsigned long long>(Signature) * 2 + Blocks * 20;
                }
                if (Ready)
                {
                    Index.resize(DirectorySize);
                    if (!ReadAt(At, Index.data(), DirectorySize))
                        Index.clear();
                }
            }
        }
        CloseHandle(Handle);
        if (Index.empty())
            return;

        struct FDirectory { unsigned int Name, Child, Sibling, File; };
        struct FFile { unsigned int Name, Next; };
        FIndexReader Reader{ Index.data(), Index.size() };
        const std::string Mount = Reader.ReadString();

        const int DirectoryCount = Reader.ReadInt();
        std::vector<FDirectory> Directories;
        for (int Item = 0; Item < DirectoryCount && !Reader.Failed; ++Item)
        {
            FDirectory Directory{};
            Directory.Name = static_cast<unsigned int>(Reader.ReadInt());
            Directory.Child = static_cast<unsigned int>(Reader.ReadInt());
            Directory.Sibling = static_cast<unsigned int>(Reader.ReadInt());
            Directory.File = static_cast<unsigned int>(Reader.ReadInt());
            Directories.push_back(Directory);
        }

        const int FileCount = Reader.ReadInt();
        std::vector<FFile> Files;
        for (int Item = 0; Item < FileCount && !Reader.Failed; ++Item)
        {
            FFile Entry{};
            Entry.Name = static_cast<unsigned int>(Reader.ReadInt());
            Entry.Next = static_cast<unsigned int>(Reader.ReadInt());
            Reader.ReadInt();
            Files.push_back(Entry);
        }

        const int NameCount = Reader.ReadInt();
        std::vector<std::string> Names;
        for (int Item = 0; Item < NameCount && !Reader.Failed; ++Item)
            Names.push_back(Reader.ReadString());
        if (Reader.Failed || Directories.empty())
            return;

        // Depth first, without recursion: every directory is visited once
        constexpr unsigned int kNone = 0xFFFFFFFF;
        std::vector<std::pair<unsigned int, std::string>> Stack{ { 0u, Mount } };
        size_t Visited = 0;
        while (!Stack.empty() && Visited++ <= Directories.size())
        {
            auto [Current, Prefix] = std::move(Stack.back());
            Stack.pop_back();
            if (Current >= Directories.size())
                continue;

            const FDirectory& Directory = Directories[Current];
            std::string Here = Prefix;
            if (Directory.Name != kNone && Directory.Name < Names.size())
                Here += Names[Directory.Name] + "/";

            size_t Steps = 0;
            for (unsigned int Item = Directory.File; Item != kNone && Item < Files.size() && Steps++ <= Files.size(); Item = Files[Item].Next)
            {
                if (Files[Item].Name >= Names.size())
                    continue;
                const std::string& Name = Names[Files[Item].Name];
                if (Name.rfind("WID_", 0) != 0 || Name.size() <= 7 || Name.compare(Name.size() - 7, 7, ".uasset") != 0)
                    continue;
                std::string Path = ToWeaponObjectPath(Here + Name);
                if (!Path.empty() && Known.insert(Path).second)
                    Found.push_back(std::move(Path));
            }

            size_t Children = 0;
            for (unsigned int Child = Directory.Child; Child != kNone && Child < Directories.size() && Children++ <= Directories.size(); Child = Directories[Child].Sibling)
                Stack.emplace_back(Child, Here);
        }
    }

    std::vector<std::string> ListWeaponPaths(const std::wstring& PaksFolder)
    {
        std::wstring Folder = PaksFolder;
        if (Folder.empty())
        {
            // FortniteGame\Binaries\Win64\The.exe
            wchar_t Executable[MAX_PATH * 2] = {};
            GetModuleFileNameW(nullptr, Executable, static_cast<DWORD>(sizeof(Executable) / sizeof(wchar_t)));
            Folder = Executable;
            for (int Level = 0; Level < 3; ++Level)
            {
                const size_t Slash = Folder.find_last_of(L'\\');
                if (Slash == std::wstring::npos)
                    return {};
                Folder.resize(Slash);
            }
            Folder += L"\\Content\\Paks";
        }

        std::vector<std::string> Found;
        std::unordered_set<std::string> Known;
        WIN32_FIND_DATAW Item;
        const HANDLE Search = FindFirstFileW((Folder + L"\\*.utoc").c_str(), &Item);
        if (Search == INVALID_HANDLE_VALUE)
            return Found;
        do
        {
            ReadWeaponsOfContainer(Folder + L"\\" + Item.cFileName, Found, Known);
        } while (FindNextFileW(Search, &Item));
        FindClose(Search);
        return Found;
    }

    double MemoryUsedMb()
    {
        PROCESS_MEMORY_COUNTERS Counters{};
        Counters.cb = sizeof(Counters);
        if (!K32GetProcessMemoryInfo(GetCurrentProcess(), &Counters, sizeof(Counters)))
            return 0.0;
        return static_cast<double>(Counters.WorkingSetSize) / (1024.0 * 1024.0);
    }

    static unsigned long long ToNumber(const FILETIME& Time)
    {
        return (static_cast<unsigned long long>(Time.dwHighDateTime) << 32) | Time.dwLowDateTime;
    }

    double CpuPercent()
    {
        static unsigned long long LastBusy = 0;
        static unsigned long long LastWall = 0;
        FILETIME Created, Exited, Kernel, User, Wall;
        if (!GetProcessTimes(GetCurrentProcess(), &Created, &Exited, &Kernel, &User))
            return 0.0;
        GetSystemTimeAsFileTime(&Wall);

        const unsigned long long Busy = ToNumber(Kernel) + ToNumber(User);
        const unsigned long long Now = ToNumber(Wall);
        double Percent = 0.0;
        if (LastWall && Now > LastWall)
        {
            SYSTEM_INFO Info{};
            GetSystemInfo(&Info);
            Percent = 100.0 * static_cast<double>(Busy - LastBusy) / static_cast<double>(Now - LastWall) / (Info.dwNumberOfProcessors ? Info.dwNumberOfProcessors : 1);
        }
        LastBusy = Busy;
        LastWall = Now;
        return Percent;
    }
}
