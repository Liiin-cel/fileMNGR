#include "Sorter.hpp"
#include "PathUtils.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <system_error>

#ifdef _WIN32
#define _HAS_STD_BYTE 0
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace
{
    bool containsFragmentCaseInsensitive(const std::string& filenameUtf8, const std::string& fragmentUtf8)
    {
        if (fragmentUtf8.empty())
        {
            return false;
        }

        std::wstring hayWide = PathUtils::toLowerWide(PathUtils::makePath(filenameUtf8).wstring());
        std::wstring needleWide = PathUtils::toLowerWide(PathUtils::makePath(fragmentUtf8).wstring());
        return hayWide.find(needleWide) != std::wstring::npos;
    }
}

bool Sorter::isHidden(const std::string& pathStr)
{
    fs::path p = PathUtils::makePath(pathStr);
    std::string name = PathUtils::pathToString(p.filename());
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
    return PathUtils::toLowerAscii(ext);
}

std::string Sorter::buildUniqueTargetPath(const std::string& targetDir, const std::string& filename)
{
    fs::path dirPath = PathUtils::makePath(targetDir);
    fs::path basePath = PathUtils::makePath(filename);
    fs::path candidate = dirPath / basePath;

    std::error_code ec;
    if (!fs::exists(candidate, ec))
    {
        return PathUtils::pathToString(candidate);
    }

    std::wstring stem = basePath.stem().wstring();
    std::wstring ext = basePath.extension().wstring();

    for (size_t counter = 1;; ++counter)
    {
        std::wstring nextName = stem + L"_" + std::to_wstring(counter) + ext;
        fs::path nextCandidate = dirPath / nextName;
        if (!fs::exists(nextCandidate, ec))
        {
            return PathUtils::pathToString(nextCandidate);
        }
    }
}

SortStats Sorter::sortDirectory(const AppConfig& config, Logger& logger, bool dryRun)
{
    SortStats stats;
    std::error_code ec;

    fs::path root = PathUtils::makePath(config.rootPath);
    if (!fs::exists(root, ec) || !fs::is_directory(root, ec))
    {
        logger.error("Корневая папка не найдена или не является директорией: " + config.rootPath);
        stats.errors++;
        return stats;
    }

    if (dryRun)
    {
        logger.info("[DRY-RUN] Предпросмотр сортировки в директории: " + config.rootPath);
    }
    else
    {
        logger.info("Запуск сортировки в директории: " + config.rootPath);
    }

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
        std::string entryPathStr = PathUtils::pathToString(entry.path());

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

        std::string filename = PathUtils::pathToString(entry.path().filename());
        std::string targetName;
        bool matched = false;
        std::string matchedBy;

        for (std::map<std::string, std::string>::const_iterator nameIt = config.nameRules.begin();
            nameIt != config.nameRules.end(); ++nameIt)
        {
            if (containsFragmentCaseInsensitive(filename, nameIt->first))
            {
                targetName = nameIt->second;
                matched = true;
                matchedBy = "фрагменту '" + nameIt->first + "'";
                break;
            }
        }

        if (!matched)
        {
            std::string ext = toLowerExtension(PathUtils::pathToString(entry.path().extension()));
            std::map<std::string, std::string>::const_iterator ruleIt = config.sortRules.find(ext);
            if (ruleIt != config.sortRules.end())
            {
                targetName = ruleIt->second;
                matched = true;
                matchedBy = "расширению '" + ext + "'";
            }
        }

        if (!matched)
        {
            stats.skipped++;
            continue;
        }

        std::string targetLower = PathUtils::toLowerUtf8(targetName);
        if (targetLower == "skip")
        {
            stats.skipped++;
            if (dryRun)
            {
                logger.info("[DRY-RUN] Пропуск файла '" + filename + "' (отключено правилом по " + matchedBy + ")");
            }
            else
            {
                logger.info("Пропущен файл '" + filename + "' (отключено правилом по " + matchedBy + ")");
            }
            continue;
        }

        if (dryRun)
        {
            stats.moved++;
            logger.info("[DRY-RUN] Перемещение файла '" + filename + "' -> '" + targetName + "' (по " + matchedBy + ")");
            continue;
        }

        fs::path targetFolder = root / PathUtils::makePath(targetName);
        if (!fs::exists(targetFolder, ec))
        {
            if (!fs::create_directories(targetFolder, ec))
            {
                logger.error("Не удалось создать папку назначения '" + PathUtils::pathToString(targetFolder) + "': " + ec.message());
                stats.errors++;
                ec.clear();
                continue;
            }
        }

        std::string destinationStr = buildUniqueTargetPath(PathUtils::pathToString(targetFolder), filename);
        fs::path destinationPath = PathUtils::makePath(destinationStr);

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

    std::string prefix = dryRun ? "[DRY-RUN] Предпросмотр завершён." : "Сортировка завершена.";
    logger.info(
        prefix + " Проверено: " + std::to_string(stats.scanned) +
        ", перемещено: " + std::to_string(stats.moved) +
        ", пропущено: " + std::to_string(stats.skipped) +
        ", ошибок: " + std::to_string(stats.errors)
    );

    return stats;
}