#include "Sorter.hpp"

#include <cctype>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace
{
#ifdef _WIN32
    std::wstring decodeToWide(const std::string& text)
    {
        if (text.empty())
        {
            return L"";
        }

        int wideLen = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            nullptr,
            0
        );

        UINT codePage = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;

        if (wideLen <= 0)
        {
            codePage = CP_ACP;
            flags = 0;
            wideLen = MultiByteToWideChar(
                codePage,
                flags,
                text.data(),
                static_cast<int>(text.size()),
                nullptr,
                0
            );
        }

        if (wideLen <= 0)
        {
            return std::wstring(text.begin(), text.end());
        }

        std::wstring wide(static_cast<size_t>(wideLen), L'\0');
        MultiByteToWideChar(
            codePage,
            flags,
            text.data(),
            static_cast<int>(text.size()),
            &wide[0],
            wideLen
        );
        return wide;
    }

    std::string wideToUtf8(const std::wstring& wide)
    {
        if (wide.empty())
        {
            return "";
        }

        int utf8Len = WideCharToMultiByte(
            CP_UTF8,
            0,
            wide.data(),
            static_cast<int>(wide.size()),
            nullptr,
            0,
            nullptr,
            nullptr
        );
        if (utf8Len <= 0)
        {
            return "";
        }

        std::string out(static_cast<size_t>(utf8Len), '\0');
        WideCharToMultiByte(
            CP_UTF8,
            0,
            wide.data(),
            static_cast<int>(wide.size()),
            &out[0],
            utf8Len,
            nullptr,
            nullptr
        );
        return out;
    }

    fs::path makePath(const std::string& rawPath)
    {
        return fs::path(decodeToWide(rawPath));
    }

    std::string pathToString(const fs::path& p)
    {
        return wideToUtf8(p.wstring());
    }
#else
    fs::path makePath(const std::string& rawPath)
    {
        return fs::path(rawPath);
    }

    std::string pathToString(const fs::path& p)
    {
        return p.string();
    }
#endif
}

bool Sorter::isHidden(const std::string& pathStr)
{
    fs::path p = makePath(pathStr);
    std::string name = pathToString(p.filename());
    if (!name.empty() && name[0] == '.')
    {
        return true;
    }

#ifdef _WIN32
    DWORD attrs = GetFileAttributesW(p.wstring().c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_HIDDEN) != 0)
    {
        return true;
    }
#endif

    return false;
}

std::string Sorter::toLowerExtension(const std::string& ext)
{
    std::string lower = ext;
    for (size_t i = 0; i < lower.size(); ++i)
    {
        lower[i] = static_cast<char>(tolower(static_cast<unsigned char>(lower[i])));
    }
    return lower;
}

std::string Sorter::buildUniqueTargetPath(const std::string& targetDir, const std::string& filename)
{
    fs::path dirPath = makePath(targetDir);
    fs::path basePath = makePath(filename);
    fs::path candidate = dirPath / basePath;

    std::error_code ec;
    if (!fs::exists(candidate, ec))
    {
        return pathToString(candidate);
    }

    std::wstring stem = basePath.stem().wstring();
    std::wstring ext = basePath.extension().wstring();

    for (size_t counter = 1;; ++counter)
    {
        std::wstring nextName = stem + L"_" + std::to_wstring(counter) + ext;
        fs::path nextCandidate = dirPath / nextName;
        if (!fs::exists(nextCandidate, ec))
        {
            return pathToString(nextCandidate);
        }
    }
}

SortStats Sorter::sortDirectory(const AppConfig& config, Logger& logger)
{
    SortStats stats;
    std::error_code ec;

    fs::path root = makePath(config.rootPath);
    if (!fs::exists(root, ec) || !fs::is_directory(root, ec))
    {
        logger.error("Корневая папка не найдена или не является директорией: " + config.rootPath);
        stats.errors++;
        return stats;
    }

    logger.info("Запуск сортировки в директории: " + config.rootPath);

    for (fs::directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        it != end; it.increment(ec))
    {
        if (ec)
        {
            logger.warn("Ошибка при чтении элемента директории: " + ec.message());
            stats.errors++;
            ec.clear();
            continue;
        }

        const fs::directory_entry& entry = *it;
        std::string entryPathStr = pathToString(entry.path());

        if (!config.showHidden && isHidden(entryPathStr))
        {
            stats.skipped++;
            continue;
        }

        if (!entry.is_regular_file(ec))
        {
            stats.skipped++;
            continue;
        }

        stats.scanned++;

        std::string ext = toLowerExtension(pathToString(entry.path().extension()));
        std::map<std::string, std::string>::const_iterator ruleIt = config.sortRules.find(ext);
        if (ruleIt == config.sortRules.end())
        {
            stats.skipped++;
            continue;
        }

        std::string filename = pathToString(entry.path().filename());
        std::string targetName = ruleIt->second;
        std::string targetLower = toLowerExtension(targetName);
        if (targetLower == "skip")
        {
            stats.skipped++;
            logger.info("Пропущен файл '" + filename + "' (отключено правилом для расширения '" + ext + "')");
            continue;
        }

        fs::path targetFolder = root / makePath(targetName);
        if (!fs::exists(targetFolder, ec))
        {
            if (!fs::create_directories(targetFolder, ec))
            {
                logger.error("Не удалось создать папку назначения '" + pathToString(targetFolder) + "': " + ec.message());
                stats.errors++;
                ec.clear();
                continue;
            }
        }

        std::string destinationStr = buildUniqueTargetPath(pathToString(targetFolder), filename);
        fs::path destinationPath = makePath(destinationStr);

        fs::rename(entry.path(), destinationPath, ec);
        if (ec)
        {
            fs::copy_file(entry.path(), destinationPath, fs::copy_options::overwrite_existing, ec);
            if (ec)
            {
                logger.error("Ошибка перемещения файла '" + filename + "': " + ec.message());
                stats.errors++;
                ec.clear();
                continue;
            }
            fs::remove(entry.path(), ec);
            if (ec)
            {
                logger.warn("Файл скопирован, но не удалось удалить исходник '" + filename + "': " + ec.message());
                ec.clear();
            }
        }

        stats.moved++;
        logger.info("Перемещён файл '" + filename + "' -> '" + targetName + "'");
    }

    logger.info(
        "Сортировка завершена. Проверено: " + std::to_string(stats.scanned) +
        ", перемещено: " + std::to_string(stats.moved) +
        ", пропущено: " + std::to_string(stats.skipped) +
        ", ошибок: " + std::to_string(stats.errors)
    );

    return stats;
}