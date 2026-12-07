// Copyright (c) FufuLauncher Dev Team. AGPL-3.0.
#include "Config.h"
#include <Windows.h>
#include <atomic>
#include <memory>
#include <sstream>
#include <cctype>

namespace Config
{
    namespace
    {
        std::atomic<unsigned> current{15};
        std::string Trim(std::string value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) return {};
            return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
        }
        std::string Lower(std::string value)
        {
            for (auto& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return value;
        }
        bool Boolean(std::string value, bool fallback)
        {
            value = Lower(Trim(value.substr(0, value.find_first_of(";#"))));
            if (value == "1" || value == "true") return true;
            if (value == "0" || value == "false") return false;
            return fallback;
        }

        bool ChangedFile(const BYTE* buffer, const std::wstring& name)
        {
            for (;;)
            {
                const auto* change = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(buffer);
                if (change->FileNameLength == name.size() * sizeof(wchar_t) &&
                    _wcsnicmp(change->FileName, name.c_str(), name.size()) == 0) return true;
                if (!change->NextEntryOffset) return false;
                buffer += change->NextEntryOffset;
            }
        }
    }
    Settings Parse(std::string text)
    {
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
        else if (text.compare(0, 2, "\xFF\xFE") == 0)
        {
            // All section/key/value tokens are ASCII. Keep non-ASCII metadata
            // opaque rather than rewriting the user's file or its encoding.
            std::string ascii;
            for (size_t i = 2; i + 1 < text.size(); i += 2)
                ascii += text[i + 1] == 0 ? text[i] : '?';
            text = std::move(ascii);
        }
        Settings result;
        std::istringstream stream(text);
        std::string line, section;
        while (std::getline(stream, line))
        {
            line = Trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;
            if (line.front() == '[' && line.back() == ']')
            { section = Lower(Trim(line.substr(1, line.size() - 2))); continue; }
            const auto equal = line.find('=');
            if (equal == std::string::npos || Lower(Trim(line.substr(0, equal))) != "value") continue;
            const auto value = line.substr(equal + 1);
            if (section == "showelementalskillcd") result.elementalSkill = Boolean(value, result.elementalSkill);
            else if (section == "showelementalburstcd") result.elementalBurst = Boolean(value, result.elementalBurst);
            else if (section == "showchargeindicators") result.chargeIndicators = Boolean(value, result.chargeIndicators);
            else if (section == "showelementalburstenergy") result.burstEnergy = Boolean(value, result.burstEnergy);
            else if (section == "alwaysshowelementalbursticon") result.alwaysShowBurstIcon = Boolean(value, result.alwaysShowBurstIcon);
        }
        return result;
    }
    Settings Get()
    {
        const auto bits = current.load(std::memory_order_relaxed);
        return {bool(bits & 1), bool(bits & 2), bool(bits & 4), bool(bits & 8), bool(bits & 16)};
    }
    unsigned long Reload(const std::filesystem::path& path)
    {
        std::string text;
        {
            const HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle == INVALID_HANDLE_VALUE) return GetLastError();
            const std::unique_ptr<void, decltype(&CloseHandle)> file(handle, CloseHandle);
            char buffer[4096];
            for (;;)
            {
                DWORD count = 0;
                if (!ReadFile(handle, buffer, sizeof(buffer), &count, nullptr)) return GetLastError();
                if (count == 0) break;
                text.append(buffer, count);
            }
        }
        const auto settings = Parse(std::move(text));
        current.store(unsigned(settings.elementalSkill) | (unsigned(settings.elementalBurst) << 1) |
            (unsigned(settings.chargeIndicators) << 2) | (unsigned(settings.burstEnergy) << 3) |
            (unsigned(settings.alwaysShowBurstIcon) << 4),
            std::memory_order_relaxed);
        return ERROR_SUCCESS;
    }

    unsigned long Watch(const std::filesystem::path& path)
    {
        const auto name = path.filename().wstring();
        const HANDLE handle = CreateFileW(path.parent_path().c_str(), FILE_LIST_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return GetLastError();
        const std::unique_ptr<void, decltype(&CloseHandle)> directory(handle, CloseHandle);
        alignas(DWORD) BYTE buffer[4096];
        constexpr DWORD filter = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE;
        // Coalesce truncate/write/rename bursts before opening the destination.
        constexpr DWORD settleMs = 75;
        ULONGLONG reloadAt = GetTickCount64() + settleMs;
        OVERLAPPED request{};
        bool pending = false;
        try
        {
            for (;;)
            {
                if (!pending)
                {
                    request = {};
                    if (!ReadDirectoryChangesW(handle, buffer, sizeof(buffer), FALSE, filter, nullptr, &request, nullptr))
                        return GetLastError();
                    pending = true;
                }
                const auto now = GetTickCount64();
                const DWORD timeout = !reloadAt ? INFINITE : reloadAt > now ? static_cast<DWORD>(reloadAt - now) : 0;
                DWORD received = 0;
                const DWORD status = GetOverlappedResultEx(handle, &request, &received, timeout, FALSE) ?
                    ERROR_SUCCESS : GetLastError();
                if (status != WAIT_TIMEOUT)
                {
                    pending = false;
                    if (status != ERROR_SUCCESS && status != ERROR_NOTIFY_ENUM_DIR) return status;
                    if (status == ERROR_NOTIFY_ENUM_DIR || received == 0 || ChangedFile(buffer, name))
                    {
                        reloadAt = GetTickCount64() + settleMs;
                        continue;
                    }
                }
                if (reloadAt && GetTickCount64() >= reloadAt)
                {
                    const auto error = Reload(path);
                    reloadAt = error == ERROR_SHARING_VIOLATION ? GetTickCount64() + 100 : 0;
                }
            }
        }
        catch (...)
        {
            if (pending)
            {
                DWORD received = 0;
                CancelIoEx(handle, &request);
                GetOverlappedResult(handle, &request, &received, TRUE);
            }
            throw;
        }
    }
}
