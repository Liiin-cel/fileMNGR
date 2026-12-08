#include "Sorter.hpp"
#include "PathUtils.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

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

    bool moveFileSafe(const fs::path& from, const fs::path& to, Logger& logger, const std::string& displayName)
    {
        std::error_code ec;
        fs::rename(from, to, ec);
        if (!ec)
        {
            return true;
        }

        ec.clear();
        fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
        if (ec)
        {
            logger.error("Ошибка перемещения файла '" + displayName + "': " + ec.message());
            return false;
        }

        fs::remove(from, ec);
        if (ec)
        {
            logger.warn("Файл скопирован, но не удалось удалить исходник '" + displayName + "': " + ec.message());
            ec.clear();
        }

        return true;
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

std::string Sorter::getJournalPath(const AppConfig& config)
{
    fs::path root = PathUtils::makePath(config.rootPath);
    return PathUtils::pathToString(root / PathUtils::makePath(".last_sort.journal"));
}

void Sorter::saveJournal(const std::string& journalPath, const std::vector<MovedFileRecord>& records, Logger& logger)
{
    std::ofstream out(PathUtils::makePath(journalPath), std::ios::trunc);
    if (!out.is_open())
    {
        logger.warn("Не удалось сохранить журнал отката: " + journalPath);
        return;
    }

    for (size_t i = 0; i < records.size(); ++i)
    {
        out << records[i].sourcePath << "\t" << records[i].destinationPath << "\n";
    }
    out.close();
}

std::vector<MovedFileRecord> Sorter::loadJournal(const std::string& journalPath, Logger& logger)
{
    std::vector<MovedFileRecord> records;
    std::ifstream in(PathUtils::makePath(journalPath));
    if (!in.is_open())
    {
        return records;
    }

    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty())
        {
            continue;
        }
        size_t tabPos = line.find('\t');
        if (tabPos == std::string::npos)
        {
            logger.warn("Пропущена некорректная строка в журнале отката");
            continue;
        }

        MovedFileRecord rec;
        rec.sourcePath = line.substr(0, tabPos);
        rec.destinationPath = line.substr(tabPos + 1);
        if (!rec.sourcePath.empty() && !rec.destinationPath.empty())
        {
            records.push_back(rec);
        }
    }

    in.close();
    return records;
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

    std::vector<MovedFileRecord> movedRecords;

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

        if (!moveFileSafe(entry.path(), destinationPath, logger, filename))
        {
            stats.errors++;
            continue;
        }

        stats.moved++;
        movedRecords.push_back(MovedFileRecord{ entryPathStr, destinationStr });
        logger.info("Перемещён файл '" + filename + "' -> '" + targetName + "'");
    }

    if (!dryRun && !movedRecords.empty())
    {
        saveJournal(getJournalPath(config), movedRecords, logger);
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

SortStats Sorter::undoLastSort(const AppConfig& config, Logger& logger)
{
    SortStats stats;
    std::error_code ec;

    std::string journalPath = getJournalPath(config);
    fs::path journalFsPath = PathUtils::makePath(journalPath);

    if (!fs::exists(journalFsPath, ec))
    {
        logger.warn("Журнал последней сортировки не найден: " + journalPath);
        return stats;
    }

    std::vector<MovedFileRecord> records = loadJournal(journalPath, logger);
    if (records.empty())
    {
        logger.warn("Журнал последней сортировки пуст: " + journalPath);
        return stats;
    }

    logger.info("Запуск отката последней сортировки по журналу: " + journalPath);
    stats.scanned = records.size();

    for (size_t i = records.size(); i > 0; --i)
    {
        const MovedFileRecord& rec = records[i - 1];
        fs::path currentPath = PathUtils::makePath(rec.destinationPath);
        fs::path originalPath = PathUtils::makePath(rec.sourcePath);
        std::string filename = PathUtils::pathToString(originalPath.filename());

        if (!fs::exists(currentPath, ec))
        {
            logger.warn("Файл для отката не найден: " + rec.destinationPath);
            stats.skipped++;
            ec.clear();
            continue;
        }

        if (fs::exists(originalPath, ec))
        {
            logger.warn("Исходный путь уже занят, файл пропущен при откате: " + rec.sourcePath);
            stats.skipped++;
            ec.clear();
            continue;
        }

        fs::path parentDir = originalPath.parent_path();
        if (!parentDir.empty() && !fs::exists(parentDir, ec))
        {
            fs::create_directories(parentDir, ec);
            ec.clear();
        }

        if (!moveFileSafe(currentPath, originalPath, logger, filename))
        {
            stats.errors++;
            continue;
        }

        stats.moved++;
        logger.info("Откат: '" + filename + "' возвращён в '" + PathUtils::pathToString(parentDir) + "'");
    }

    if (stats.errors == 0)
    {
        fs::remove(journalFsPath, ec);
        ec.clear();
    }

    logger.info(
        "Откат завершён. Проверено записей: " + std::to_string(stats.scanned) +
        ", возвращено: " + std::to_string(stats.moved) +
        ", пропущено: " + std::to_string(stats.skipped) +
        ", ошибок: " + std::to_string(stats.errors)
    );

    return stats;
}