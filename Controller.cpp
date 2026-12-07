#include "Controller.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace
{
    std::string trimCopy(const std::string& str)
    {
        size_t first = str.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
        {
            return "";
        }
        size_t last = str.find_last_not_of(" \t\r\n");
        return str.substr(first, (last - first + 1));
    }

    std::string toLowerCopy(const std::string& str)
    {
        std::string out = str;
        for (size_t i = 0; i < out.size(); ++i)
        {
            out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
        }
        return out;
    }

    std::string normalizeExt(const std::string& rawExt)
    {
        std::string ext = toLowerCopy(trimCopy(rawExt));
        if (!ext.empty() && ext[0] != '.')
        {
            ext = "." + ext;
        }
        return ext;
    }
} 

Controller::Controller(const std::string& configPath)
    : configPath_(configPath),
    config_(Config::load(configPath)),
    logger_(config_.logFile),
    running_(true)
{
    logger_.info("Приложение запущено. Конфиг загружен из: " + configPath_);
}

bool Controller::isRunning() const
{
    return running_;
}

const AppConfig& Controller::getConfig() const
{
    return config_;
}

CommandResult Controller::execute(ActionType action, const std::string& arg)
{
    switch (action)
    {
    case ActionType::ShowConfig:
        return handleShowConfig();
    case ActionType::ReloadConfig:
        return handleReloadConfig();
    case ActionType::SaveConfig:
        return handleSaveConfig();
    case ActionType::SetRule:
        return handleSetRule(arg);
    case ActionType::RemoveRule:
        return handleRemoveRule(arg);
    case ActionType::RunSort:
        return handleRunSort();
    case ActionType::ListDir:
        return handleListDir(arg);
    case ActionType::ChangeDir:
        return handleChangeDir(arg);
    case ActionType::ToggleHidden:
        return handleToggleHidden();
    case ActionType::Exit:
        return handleExit();
    default:
        logger_.warn("Получена неизвестная команда");
        return CommandResult{ false, false, "Неизвестная команда" };
    }
}

CommandResult Controller::handleShowConfig()
{
    std::ostringstream out;
    out << "Текущая конфигурация:\n"
        << "  root_path    = " << config_.rootPath << "\n"
        << "  log_file     = " << config_.logFile << "\n"
        << "  show_hidden  = " << (config_.showHidden ? "true" : "false") << "\n"
        << "  default_sort = " << config_.defaultSort << "\n"
        << "  правил       = " << config_.sortRules.size();

    for (const auto& rule : config_.sortRules)
    {
        out << "\n    " << rule.first << " -> " << rule.second;
    }

    return CommandResult{ true, false, out.str() };
}

CommandResult Controller::handleReloadConfig()
{
    config_ = Config::load(configPath_);
    logger_.info("Конфигурация перезагружена из: " + configPath_);
    return CommandResult{ true, false, "Конфигурация обновлена" };
}

CommandResult Controller::handleSaveConfig()
{
    Config::save(configPath_, config_);
    logger_.info("Конфигурация сохранена в: " + configPath_);
    return CommandResult{ true, false, "Конфигурация сохранена в " + configPath_ };
}

CommandResult Controller::handleSetRule(const std::string& arg)
{
    size_t colonPos = arg.find(':');
    if (colonPos == std::string::npos)
    {
        return CommandResult{ false, false, "Формат правила: .расширение:папка_или_skip" };
    }

    std::string ext = normalizeExt(arg.substr(0, colonPos));
    std::string target = trimCopy(arg.substr(colonPos + 1));

    if (ext.empty() || ext == "." || target.empty())
    {
        return CommandResult{ false, false, "Некорректное правило. Укажите расширение и цель" };
    }

    config_.sortRules[ext] = target;
    logger_.info("Задано правило сортировки: " + ext + " -> " + target);
    return CommandResult{ true, false, "Правило сохранено в памяти: " + ext + " -> " + target };
}

CommandResult Controller::handleRemoveRule(const std::string& arg)
{
    std::string ext = normalizeExt(arg);
    if (ext.empty() || ext == ".")
    {
        return CommandResult{ false, false, "Укажите расширение для удаления правила" };
    }

    size_t erased = config_.sortRules.erase(ext);
    if (erased == 0)
    {
        return CommandResult{ false, false, "Правило для расширения не найдено: " + ext };
    }

    logger_.info("Удалено правило сортировки для расширения: " + ext);
    return CommandResult{ true, false, "Удалено правило для " + ext };
}

CommandResult Controller::handleRunSort()
{
    SortStats stats = Sorter::sortDirectory(config_, logger_);

    std::ostringstream out;
    out << "Сортировка завершена. Проверено: " << stats.scanned
        << ", перемещено: " << stats.moved
        << ", пропущено: " << stats.skipped
        << ", ошибок: " << stats.errors;

    CommandResult res;
    res.ok = (stats.errors == 0);
    res.message = out.str();
    res.sortStats = stats;
    return res;
}

CommandResult Controller::handleListDir(const std::string& targetPath)
{
    std::string dirStr = targetPath.empty() ? config_.rootPath : targetPath;
    std::error_code ec;
    fs::path dirPath(dirStr);

    if (!fs::exists(dirPath, ec) || !fs::is_directory(dirPath, ec))
    {
        logger_.warn("Попытка просмотра несуществующей директории: " + dirStr);
        return CommandResult{ false, false, "Директория не найдена: " + dirStr };
    }

    CommandResult res;
    res.ok = true;

    for (fs::directory_iterator it(dirPath, fs::directory_options::skip_permission_denied, ec), end;
        it != end; it.increment(ec))
    {
        if (ec)
        {
            ec.clear();
            continue;
        }

        const fs::directory_entry& entry = *it;
        std::string name = entry.path().filename().string();
        bool hidden = (!name.empty() && name[0] == '.');

#ifdef _WIN32
        DWORD attrs = GetFileAttributesA(entry.path().string().c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_HIDDEN) != 0)
        {
            hidden = true;
        }
#endif

        if (!config_.showHidden && hidden)
        {
            continue;
        }

        DirEntryInfo info;
        info.name = name;
        info.isDirectory = entry.is_directory(ec);
        info.isHidden = hidden;
        ec.clear();

        res.entries.push_back(info);
    }

    std::sort(res.entries.begin(), res.entries.end(), [](const DirEntryInfo& a, const DirEntryInfo& b) {
        if (a.isDirectory != b.isDirectory)
        {
            return a.isDirectory > b.isDirectory;
        }
        return a.name < b.name;
        });

    res.message = "Содержимое директории: " + fs::weakly_canonical(dirPath, ec).string();
    return res;
}

CommandResult Controller::handleChangeDir(const std::string& targetPath)
{
    if (targetPath.empty())
    {
        return CommandResult{ false, false, "Не указан путь для перехода" };
    }

    std::error_code ec;
    fs::path base(config_.rootPath);
    fs::path nextPath = fs::path(targetPath).is_absolute()
        ? fs::path(targetPath)
        : (base / targetPath);

    if (!fs::exists(nextPath, ec) || !fs::is_directory(nextPath, ec))
    {
        logger_.warn("Не удалось сменить директорию на: " + nextPath.string());
        return CommandResult{ false, false, "Папка не существует: " + nextPath.string() };
    }

    fs::path normalized = fs::weakly_canonical(nextPath, ec);
    config_.rootPath = ec ? nextPath.lexically_normal().string() : normalized.string();

    logger_.info("Текущая директория изменена на: " + config_.rootPath);
    return CommandResult{ true, false, "Текущая директория: " + config_.rootPath };
}

CommandResult Controller::handleToggleHidden()
{
    config_.showHidden = !config_.showHidden;
    std::string state = config_.showHidden ? "включён" : "выключен";
    logger_.info("Показ скрытых файлов " + state);
    return CommandResult{ true, false, "Показ скрытых файлов " + state };
}

CommandResult Controller::handleExit()
{
    running_ = false;
    logger_.info("Завершение работы приложения по команде пользователя");
    return CommandResult{ true, true, "Работа программы завершена" };
}