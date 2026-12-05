#pragma once

#include "Config.hpp"
#include "Logger.hpp"

#include <string>

struct SortStats {
    size_t scanned = 0;
    size_t moved = 0;
    size_t skipped = 0;
    size_t errors = 0;
};

class Sorter {
public:
    static SortStats sortDirectory(const AppConfig& config, Logger& logger);

};