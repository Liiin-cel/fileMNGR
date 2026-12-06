#include "Config.hpp"
#include "Logger.hpp"
#include "Sorter.hpp"
#include <iostream>

int main() {
    AppConfig cfg = Config::load("Config.txt");
    cfg.rootPath = "test_sort";

    Logger logger(cfg.logFile);
    SortStats stats = Sorter::sortDirectory(cfg, logger);

    std::cout << "Scanned: " << stats.scanned
        << ", Moved: " << stats.moved
        << ", Skipped: " << stats.skipped
        << ", Errors: " << stats.errors << "\n";

    return 0;
}