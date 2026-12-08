#pragma once

#include "Config.hpp"
#include "Logger.hpp"

#include <string>
#include <vector>

struct SortStats {
    size_t scanned = 0;
    size_t moved = 0;
    size_t skipped = 0;
    size_t errors = 0;
};

struct MovedFileRecord {
    std::string sourcePath;
    std::string destinationPath;
};

class Sorter {
public:
    static SortStats sortDirectory(const AppConfig& config, Logger& logger, bool dryRun = false);
    static SortStats undoLastSort(const AppConfig& config, Logger& logger);

private:
    static bool isHidden(const std::string& pathStr);
    static std::string toLowerExtension(const std::string& ext);
    static std::string buildUniqueTargetPath(const std::string& targetDir, const std::string& filename);
    static std::string getJournalPath(const AppConfig& config);
    static void saveJournal(const std::string& journalPath, const std::vector<MovedFileRecord>& records, Logger& logger);
    static std::vector<MovedFileRecord> loadJournal(const std::string& journalPath, Logger& logger);
};