#include "Config.hpp"
#include "Logger.hpp"
#include "Sorter.hpp"
#include <iostream>

int main() {
    AppConfig cfg = Config::load("Config.txt");
    Logger logger(cfg.logFile);

    SortStats stats = Sorter::sortDirectory(cfg, logger);

    std::cout << "Проверено: " << stats.scanned
              << ", перемещено: " << stats.moved
              << ", пропущено: " << stats.skipped
              << ", ошибок: " << stats.errors << "\n";

    return 0;
}