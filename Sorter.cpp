#include "Sorter.hpp"

#include <cctype>
#include <filesystem>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;
using namespace std;

bool Sorter::isHidden(const string& pathStr)
{
    fs::path p(pathStr);
    string name = p.filename().string();
    if (!name.empty() && name[0] == '.')
    {
        return true;
    }

#ifdef _WIN32
    DWORD attrs = GetFileAttributesA(pathStr.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_HIDDEN) != 0)
    {
        return true;
    }
#endif

    return false;
}

string Sorter::toLowerExtension(const string& ext)
{
    string lower = ext;
    for (size_t i = 0; i < lower.size(); ++i)
    {
        lower[i] = static_cast<char>(tolower(static_cast<unsigned char>(lower[i])));
    }
    return lower;
}

string Sorter::buildUniqueTargetPath(const string& targetDir, const string& filename)
{
    fs::path dirPath(targetDir);
    fs::path candidate = dirPath / filename;

    if (!fs::exists(candidate))
    {
        return candidate.string();
    }

    fs::path basePath(filename);
    string stem = basePath.stem().string();
    string ext = basePath.extension().string();

    for (size_t counter = 1;; ++counter)
    {
        string nextName = stem + "_" + to_string(counter) + ext;
        fs::path nextCandidate = dirPath / nextName;
        if (!fs::exists(nextCandidate))
        {
            return nextCandidate.string();
        }
    }
}

SortStats Sorter::sortDirectory(const AppConfig& config, Logger& logger)
{
    SortStats stats;
    error_code ec;

    fs::path root(config.rootPath);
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
        string entryPathStr = entry.path().string();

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

        string ext = toLowerExtension(entry.path().extension().string());
        map<string, string>::const_iterator ruleIt = config.sortRules.find(ext);
        if (ruleIt == config.sortRules.end())
        {
            stats.skipped++;
            continue;
        }

        string filename = entry.path().filename().string();
        string targetName = ruleIt->second;
        string targetLower = toLowerExtension(targetName);
        if (targetLower == "skip")
        {
            stats.skipped++;
            logger.info("Пропущен файл '" + filename + "' (отключено правилом для расширения '" + ext + "')");
            continue;
        }

        fs::path targetFolder = root / targetName;
        if (!fs::exists(targetFolder, ec))
        {
            if (!fs::create_directories(targetFolder, ec))
            {
                logger.error("Не удалось создать папку назначения '" + targetFolder.string() + "': " + ec.message());
                stats.errors++;
                ec.clear();
                continue;
            }
        }

        string destinationStr = buildUniqueTargetPath(targetFolder.string(), filename);
        fs::path destinationPath(destinationStr);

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
        "Сортировка завершена. Проверено: " + to_string(stats.scanned) +
        ", перемещено: " + to_string(stats.moved) +
        ", пропущено: " + to_string(stats.skipped) +
        ", ошибок: " + to_string(stats.errors)
    );

    return stats;
}