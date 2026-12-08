#include "Controller.hpp"
#include <iostream>
#include <string>

namespace
{
    bool readLineOrCancel(const std::string& prompt, std::string& out)
    {
        std::cout << prompt << " (Пустой Enter или 'b' для отмены): ";
        if (!std::getline(std::cin, out))
        {
            return false;
        }
        if (out.empty() || out == "b")
        {
            std::cout << "Действие отменено, возврат в меню.\n";
            return false;
        }
        return true;
    }
}

int main()
{
    Controller controller("Config.txt");

    while (controller.isRunning())
    {
        std::cout << "\n1 - Показать конфиг\n"
            << "2 - Перезагрузить конфиг\n"
            << "3 - Добавить/изменить правило (.ext:папка или .ext:skip)\n"
            << "4 - Удалить правило (.ext)\n"
            << "5 - Сохранить конфиг в файл\n"
            << "6 - Показать содержимое папки\n"
            << "7 - Сменить папку\n"
            << "8 - Переключить скрытые файлы\n"
            << "9 - Запустить сортировку\n"
            << "10 - Предпросмотр сортировки (dry-run)\n"
            << "13 - Откатить последнюю сортировку\n"
            << "11 - Добавить/изменить правило по фрагменту (фрагмент:папка или фрагмент:skip)\n"
            << "12 - Удалить правило по фрагменту (фрагмент)\n"
            << "0 - Выход\n"
            << "> ";

        int choice = -1;
        if (!(std::cin >> choice))
        {
            std::cin.clear();
            std::string junk;
            std::getline(std::cin, junk);
            continue;
        }

        std::string junk;
        std::getline(std::cin, junk);

        CommandResult res;
        if (choice == 1)
        {
            res = controller.execute(ActionType::ShowConfig);
        }
        else if (choice == 2)
        {
            res = controller.execute(ActionType::ReloadConfig);
        }
        else if (choice == 3)
        {
            std::string ruleArg;
            if (!readLineOrCancel("Введите правило (.ext:папка или .ext:skip)", ruleArg))
            {
                continue;
            }
            res = controller.execute(ActionType::SetRule, ruleArg);
        }
        else if (choice == 4)
        {
            std::string extArg;
            if (!readLineOrCancel("Введите расширение для удаления", extArg))
            {
                continue;
            }
            res = controller.execute(ActionType::RemoveRule, extArg);
        }
        else if (choice == 5)
        {
            res = controller.execute(ActionType::SaveConfig);
        }
        else if (choice == 6)
        {
            res = controller.execute(ActionType::ListDir);
            if (!res.message.empty())
            {
                std::cout << res.message << "\n";
            }
            for (const auto& entry : res.entries)
            {
                std::cout << (entry.isDirectory ? "[DIR]  " : "[FILE] ")
                    << entry.name
                    << (entry.isHidden ? " (hidden)" : "") << "\n";
            }
            continue;
        }
        else if (choice == 7)
        {
            std::string path;
            if (!readLineOrCancel("Введите путь", path))
            {
                continue;
            }
            res = controller.execute(ActionType::ChangeDir, path);
        }
        else if (choice == 8)
        {
            res = controller.execute(ActionType::ToggleHidden);
        }
        else if (choice == 9)
        {
            res = controller.execute(ActionType::RunSort);
        }
        else if (choice == 10)
        {
            res = controller.execute(ActionType::PreviewSort);
        }
        else if (choice == 13)
        {
            res = controller.execute(ActionType::UndoSort);
        }
        else if (choice == 11)
        {
            std::string ruleArg;
            if (!readLineOrCancel("Введите правило (фрагмент:папка или фрагмент:skip)", ruleArg))
            {
                continue;
            }
            res = controller.execute(ActionType::SetNameRule, ruleArg);
        }
        else if (choice == 12)
        {
            std::string fragArg;
            if (!readLineOrCancel("Введите фрагмент имени для удаления", fragArg))
            {
                continue;
            }
            res = controller.execute(ActionType::RemoveNameRule, fragArg);
        }
        else if (choice == 0)
        {
            res = controller.execute(ActionType::Exit);
        }
        else
        {
            std::cout << "Неизвестный пункт\n";
            continue;
        }

        if (!res.message.empty())
        {
            std::cout << res.message << "\n";
        }
    }

    return 0;
}