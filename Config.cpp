#include "Config.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    std::wstring toWidePath(const std::string& text)
    {
        if (text.empty())
        {
            return L"";
        }
        int len = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            nullptr,
            0
        );
        UINT cp = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;
        if (len <= 0)
        {
            cp = CP_ACP;
            flags = 0;
            len = MultiByteToWideChar(
                cp,
                flags,
                text.data(),
                static_cast<int>(text.size()),
                nullptr,
                0
            );
        }
        if (len <= 0)
        {
            return std::wstring(text.begin(), text.end());
        }
        std::wstring out(static_cast<size_t>(len), L'\0');
        MultiByteToWideChar(
            cp,
            flags,
            text.data(),
            static_cast<int>(text.size()),
            &out[0],
            len
        );
        return out;
    }
}
#endif

using namespace std;

string Config::trim(const string& str)
{
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == string::npos)
    {
        return "";
    }
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

string Config::toLower(const string& str)
{
    string result = str;
    for (size_t i = 0; i < result.size(); ++i)
    {
        result[i] = static_cast<char>(tolower(static_cast<unsigned char>(result[i])));
    }
    return result;
}

void Config::save(const string& filename, const AppConfig& config)
{
#ifdef _WIN32
    ofstream file(toWidePath(filename));
#else
    ofstream file(filename);
#endif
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
    for (map<string, string>::const_iterator it = config.sortRules.begin();
        it != config.sortRules.end(); ++it)
    {
        file << "rule = " << it->first << ":" << it->second << "\n";
    }

    file.close();
}

void Config::saveDefault(const string& filename)
{
    AppConfig defaults;
    defaults.sortRules[".jpg"] = "Images";
    defaults.sortRules[".jpeg"] = "Images";
    defaults.sortRules[".png"] = "Images";
    defaults.sortRules[".pdf"] = "Documents";
    defaults.sortRules[".txt"] = "Documents";
    defaults.sortRules[".docx"] = "Documents";
    defaults.sortRules[".mp3"] = "Audio";
    defaults.sortRules[".mp4"] = "Video";
    defaults.sortRules[".zip"] = "Archives";
    defaults.sortRules[".rar"] = "Archives";
    defaults.sortRules[".7z"] = "Archives";
    defaults.sortRules[".tar"] = "Archives";
    defaults.sortRules[".gz"] = "Archives";

    save(filename, defaults);
}

AppConfig Config::load(const string& filename)
{
    AppConfig config;
#ifdef _WIN32
    ifstream file(toWidePath(filename));
#else
    ifstream file(filename);
#endif
    if (!file.is_open())
    {
        saveDefault(filename);
        return config;
    }

    string line;
    while (getline(file, line))
    {
        line = trim(line);
        if (line.empty() || line[0] == '#')
        {
            continue;
        }

        size_t eqPos = line.find('=');
        if (eqPos == string::npos)
        {
            continue;
        }

        string key = trim(line.substr(0, eqPos));
        string value = trim(line.substr(eqPos + 1));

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
            string lowerVal = toLower(value);
            config.showHidden = (lowerVal == "true" || lowerVal == "1" || lowerVal == "yes");
        }
        else if (key == "default_sort")
        {
            config.defaultSort = value;
        }
        else if (key == "rule")
        {
            size_t colonPos = value.find(':');
            if (colonPos != string::npos)
            {
                string ext = toLower(trim(value.substr(0, colonPos)));
                string folder = trim(value.substr(colonPos + 1));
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
    }

    file.close();
    return config;
}