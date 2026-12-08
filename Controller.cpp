#include "Controller.hpp"
#include "PathUtils.hpp"

#include <algorithm>
#include <filesystem>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#define _HAS_STD_BYTE 0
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

    std::string normalizeExt(const std::string& rawExt)
    {
        std::string ext = PathUtils::toLowerAscii(trimCopy(rawExt));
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
    case ActionType::SetNameRule:
        return handleSetNameRule(arg);
    case ActionType::RemoveNameRule:
        return handleRemoveNameRule(arg);
    case ActionType::RunSort:
        return handleRunSort();
    case ActionType::PreviewSort:
        return handlePreviewSort();
    case ActionType::UndoSort:
        return handleUndoSort();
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
        << "  root_path        = " << config_.rootPath << "\n"
        << "  log_file         = " << config_.logFile << "\n"
        << "  show_hidden      = " << (config_.showHidden ? "true" : "false") << "\n"
        << "  default_sort     = " << config_.defaultSort << "\n"
        << "  правил (расш.)   = " << config_.sortRules.size();

    for (const auto& rule : config_.sortRules)
    {
        out << "\n    " << rule.first << " -> " << rule.second;
    }

    out << "\n  правил (фрагмент)= " << config_.nameRules.size();
    for (const auto& rule : config_.nameRules)
    {
        out << "\n    [" << rule.first << "] -> " << rule.second;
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

CommandResult Controller::handleSetNameRule(const std::string& arg)
{
    size_t colonPos = arg.find(':');
    if (colonPos == std::string::npos)
    {
        return CommandResult{ false, false, "Формат правила: фрагмент:папка_или_skip" };
    }

    std::string fragment = PathUtils::toLowerUtf8(trimCopy(arg.substr(0, colonPos)));
    std::string target = trimCopy(arg.substr(colonPos + 1));

    if (fragment.empty() || target.empty())
    {
        return CommandResult{ false, false, "Некорректное правило. Укажите фрагмент имени и цель" };
    }

    config_.nameRules[fragment] = target;
    logger_.info("Задано правило по фрагменту имени: '" + fragment + "' -> " + target);
    return CommandResult{ true, false, "Правило по фрагменту сохранено в памяти: '" + fragment + "' -> " + target };
}

CommandResult Controller::handleRemoveNameRule(const std::string& arg)
{
    std::string fragment = PathUtils::toLowerUtf8(trimCopy(arg));
    if (fragment.empty())
    {
        return CommandResult{ false, false, "Укажите фрагмент имени для удаления правила" };
    }

    size_t erased = config_.nameRules.erase(fragment);
    if (erased == 0)
    {
        return CommandResult{ false, false, "Правило для фрагмента не найдено: '" + fragment + "'" };
    }

    logger_.info("Удалено правило по фрагменту имени: '" + fragment + "'");
    return CommandResult{ true, false, "Удалено правило для фрагмента '" + fragment + "'" };
}

CommandResult Controller::handleRunSort()
{
    SortStats stats = Sorter::sortDirectory(config_, logger_, false);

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

CommandResult Controller::handlePreviewSort()
{
    SortStats stats = Sorter::sortDirectory(config_, logger_, true);

    std::ostringstream out;
    out << "[DRY-RUN] Предпросмотр завершён (файлы не перемещались). Проверено: " << stats.scanned
        << ", к перемещению: " << stats.moved
        << ", пропущено: " << stats.skipped
        << ", ошибок: " << stats.errors;

    CommandResult res;
    res.ok = (stats.errors == 0);
    res.message = out.str();
    res.sortStats = stats;
    return res;
}

CommandResult Controller::handleUndoSort()
{
    SortStats stats = Sorter::undoLastSort(config_, logger_);

    std::ostringstream out;
    out << "Откат завершён. Записей в журнале: " << stats.scanned
        << ", возвращено: " << stats.moved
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
    fs::path dirPath = PathUtils::makePath(dirStr);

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
        std::string name = PathUtils::pathToString(entry.path().filename());
        bool hidden = (!name.empty() && name[0] == '.');

#ifdef _WIN32
        DWORD attrs = GetFileAttributesW(entry.path().wstring().c_str());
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
        std::wstring wa = PathUtils::toLowerWide(PathUtils::makePath(a.name).wstring());
        std::wstring wb = PathUtils::toLowerWide(PathUtils::makePath(b.name).wstring());
        if (wa != wb)
        {
            return wa < wb;
        }
        return a.name < b.name;
        });

    fs::path canonical = fs::weakly_canonical(dirPath, ec);
    res.message = "Содержимое директории: " + PathUtils::pathToString(ec ? dirPath : canonical);
    return res;
}

CommandResult Controller::handleChangeDir(const std::string& targetPath)
{
    if (targetPath.empty())
    {
        return CommandResult{ false, false, "Не указан путь для перехода" };
    }

    std::error_code ec;
    fs::path base = PathUtils::makePath(config_.rootPath);
    fs::path inputPath = PathUtils::makePath(targetPath);
    fs::path nextPath = inputPath.is_absolute()
        ? inputPath
        : (base / inputPath);

    if (!fs::exists(nextPath, ec) || !fs::is_directory(nextPath, ec))
    {
        std::string failedStr = PathUtils::pathToString(nextPath);
        logger_.warn("Не удалось сменить директорию на: " + failedStr);
        return CommandResult{ false, false, "Папка не существует: " + failedStr };
    }

    fs::path normalized = fs::weakly_canonical(nextPath, ec);
    fs::path finalPath = ec ? nextPath.lexically_normal() : normalized;
    config_.rootPath = PathUtils::pathToString(finalPath);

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