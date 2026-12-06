#include "Controller.hpp"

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
    //  вывод текущей конфигурации
    return CommandResult{ false, false, "Не реализовано" };
}

CommandResult Controller::handleReloadConfig()
{
    // перезагрузка конфигурации из файла
    return CommandResult{ false, false, "Не реализовано" };
}

CommandResult Controller::handleRunSort()
{
    // запуск сортировки через Sorter
    return CommandResult{ false, false, "Не реализовано" };
}

CommandResult Controller::handleListDir(const std::string& targetPath)
{
    (void)targetPath;
    //  просмотр содержимого директории
    return CommandResult{ false, false, "Не реализовано" };
}

CommandResult Controller::handleChangeDir(const std::string& targetPath)
{
    (void)targetPath;
    //смена текущей директории
    return CommandResult{ false, false, "Не реализовано" };
}

CommandResult Controller::handleToggleHidden()
{
    // переключение отображения скрытых файлов
    return CommandResult{ false, false, "Не реализовано" };
}

CommandResult Controller::handleExit()
{
    running_ = false;
    logger_.info("Завершение работы приложения по команде пользователя");
    return CommandResult{ true, true, "Работа программы завершена" };
}