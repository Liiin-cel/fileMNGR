#include "Controller.hpp"

#include <sstream>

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
    (void)targetPath;
    // просмотр содержимого директории
    return CommandResult{ false, false, "Не реализовано" };
}

CommandResult Controller::handleChangeDir(const std::string& targetPath)
{
    (void)targetPath;
    // смена текущей директории
    return CommandResult{ false, false, "Не реализовано" };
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