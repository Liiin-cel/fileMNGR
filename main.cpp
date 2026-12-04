#include "Config.hpp"
#include "Logger.hpp"

#include <iostream>
#include <map>
#include <string>

using namespace std;

int main() {
    AppConfig cfg = Config::load("Config.txt");
    Logger logger(cfg.logFile, true);

    logger.info("Конфигурация загружена. Корневая папка: " + cfg.rootPath);
    logger.info("Режим сортировки по умолчанию: " + cfg.defaultSort);
    logger.info("Показывать скрытые файлы: " + string(cfg.showHidden ? "true" : "false"));

    if (cfg.sortRules.empty()) {
        logger.warn("Список правил сортировки пуст");
    }
    else {
        logger.info("Загружено правил сортировки: " + to_string(cfg.sortRules.size()));
        for (map<string, string>::const_iterator it = cfg.sortRules.begin();
            it != cfg.sortRules.end(); ++it) {
            logger.info("Правило: " + it->first + " -> " + it->second);
        }
    }

    cout << "\n--- Итоговые значения в памяти ---\n";
    cout << "rootPath: " << cfg.rootPath << "\n";
    cout << "logFile: " << cfg.logFile << "\n";
    cout << "showHidden: " << (cfg.showHidden ? "true" : "false") << "\n";
    cout << "defaultSort: " << cfg.defaultSort << "\n";

    return 0;
}