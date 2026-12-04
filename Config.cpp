#include "Config.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

using namespace std;

string Config::trim(const string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == string::npos) {
        return "";
    }
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

string Config::toLower(const string& str) {
    string result = str;
    for (size_t i = 0; i < result.size(); ++i) {
        result[i] = static_cast<char>(tolower(static_cast<unsigned char>(result[i])));
    }
    return result;
}

void Config::save(const string& filename, const AppConfig& config) {
    ofstream file(filename);
    if (!file.is_open()) {
        return;
    }

    file << "# Конфигурация файлового менеджера\n";
    file << "root_path = " << config.rootPath << "\n";
    file << "log_file = " << config.logFile << "\n";
    file << "show_hidden = " << (config.showHidden ? "true" : "false") << "\n";
    file << "default_sort = " << config.defaultSort << "\n\n";

    file << "# Правила сортировки по расширениям (формат: rule = .расширение:папка_назначения)\n";
    for (map<string, string>::const_iterator it = config.sortRules.begin();
        it != config.sortRules.end(); ++it) {
        file << "rule = " << it->first << ":" << it->second << "\n";
    }

    file.close();
}

void Config::saveDefault(const string& filename) {
    AppConfig defaults;
    defaults.sortRules[".jpg"] = "Images";
    defaults.sortRules[".jpeg"] = "Images";
    defaults.sortRules[".png"] = "Images";
    defaults.sortRules[".pdf"] = "Documents";
    defaults.sortRules[".txt"] = "Documents";
    defaults.sortRules[".docx"] = "Documents";
    defaults.sortRules[".mp3"] = "Audio";
    defaults.sortRules[".mp4"] = "Video";

    save(filename, defaults);
}