#include "Config.hpp"
#include "PathUtils.hpp"

#include <fstream>

std::string Config::trim(const std::string& str)
{
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
    {
        return "";
    }
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

std::string Config::toLower(const std::string& str)
{
    return PathUtils::toLowerUtf8(str);
}

void Config::save(const std::string& filename, const AppConfig& config)
{
    std::ofstream file(PathUtils::makePath(filename));
    if (!file.is_open())
    {
        return;
    }

    file << "# Конфигурация файлового менеджера\n";
    file << "root_path = " << config.rootPath << "\n";
    file << "log_file = " << config.logFile << "\n";
    file << "show_hidden = " << (config.showHidden ? "true" : "false") << "\n";
    file << "default_sort = " << config.defaultSort << "\n\n";

    file << "# Правила сортировки по расширениям (формат: rule = .расширение:папка_назначения)\n";
    for (std::map<std::string, std::string>::const_iterator it = config.sortRules.begin();
        it != config.sortRules.end(); ++it)
    {
        file << "rule = " << it->first << ":" << it->second << "\n";
    }

    if (!config.nameRules.empty())
    {
        file << "\n# Правила сортировки по фрагменту имени (формат: name_rule = фрагмент:папка_или_skip)\n";
        for (std::map<std::string, std::string>::const_iterator it = config.nameRules.begin();
            it != config.nameRules.end(); ++it)
        {
            file << "name_rule = " << it->first << ":" << it->second << "\n";
        }
    }

    file.close();
}

void Config::saveDefault(const std::string& filename)
{
    AppConfig defaults;

    defaults.sortRules[".pdf"] = "PDF";
    defaults.sortRules[".doc"] = "Word";
    defaults.sortRules[".docx"] = "Word";
    defaults.sortRules[".xls"] = "Excel";
    defaults.sortRules[".xlsx"] = "Excel";
    defaults.sortRules[".txt"] = "Documents";
    defaults.sortRules[".md"] = "Markdown";

    defaults.sortRules[".cpp"] = "SourceCode";
    defaults.sortRules[".cxx"] = "SourceCode";
    defaults.sortRules[".cc"] = "SourceCode";
    defaults.sortRules[".c"] = "SourceCode";
    defaults.sortRules[".hpp"] = "SourceCode";
    defaults.sortRules[".hxx"] = "SourceCode";
    defaults.sortRules[".h"] = "SourceCode";

    defaults.sortRules[".obj"] = "BuildArtifacts";
    defaults.sortRules[".o"] = "BuildArtifacts";
    defaults.sortRules[".exe"] = "Executables";

    defaults.sortRules[".jpg"] = "Images";
    defaults.sortRules[".jpeg"] = "Images";
    defaults.sortRules[".png"] = "Images";
    defaults.sortRules[".gif"] = "Images";
    defaults.sortRules[".mp3"] = "Audio";
    defaults.sortRules[".mp4"] = "Video";
    defaults.sortRules[".zip"] = "Archives";
    defaults.sortRules[".rar"] = "Archives";
    defaults.sortRules[".7z"] = "Archives";
    defaults.sortRules[".tar"] = "Archives";
    defaults.sortRules[".gz"] = "Archives";

    save(filename, defaults);
}

AppConfig Config::load(const std::string& filename)
{
    AppConfig config;
    std::ifstream file(PathUtils::makePath(filename));
    if (!file.is_open())
    {
        saveDefault(filename);
        return config;
    }

    std::string line;
    while (std::getline(file, line))
    {
        line = trim(line);
        if (line.empty() || line[0] == '#')
        {
            continue;
        }

        size_t eqPos = line.find('=');
        if (eqPos == std::string::npos)
        {
            continue;
        }

        std::string key = trim(line.substr(0, eqPos));
        std::string value = trim(line.substr(eqPos + 1));

        if (key == "root_path")
        {
            config.rootPath = value;
        }
        else if (key == "log_file")
        {
            config.logFile = value;
        }
        else if (key == "show_hidden")
        {
            std::string lowerVal = toLower(value);
            config.showHidden = (lowerVal == "true" || lowerVal == "1" || lowerVal == "yes");
        }
        else if (key == "default_sort")
        {
            config.defaultSort = value;
        }
        else if (key == "rule")
        {
            size_t colonPos = value.find(':');
            if (colonPos != std::string::npos)
            {
                std::string ext = PathUtils::toLowerAscii(trim(value.substr(0, colonPos)));
                std::string folder = trim(value.substr(colonPos + 1));
                if (!ext.empty() && !folder.empty())
                {
                    if (ext[0] != '.')
                    {
                        ext = "." + ext;
                    }
                    config.sortRules[ext] = folder;
                }
            }
        }
        else if (key == "name_rule")
        {
            size_t colonPos = value.find(':');
            if (colonPos != std::string::npos)
            {
                std::string fragment = toLower(trim(value.substr(0, colonPos)));
                std::string folder = trim(value.substr(colonPos + 1));
                if (!fragment.empty() && !folder.empty())
                {
                    config.nameRules[fragment] = folder;
                }
            }
        }
    }

    file.close();
    return config;
}