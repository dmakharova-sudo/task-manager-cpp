#include "menu.h"
#include <filesystem>
#include <iostream>

int main() {
    namespace fs = std::filesystem;
    try {
        // При запуске из bin и из корня проекта открываем один список.
        // Отдельная копия программы по-прежнему работает в своей рабочей папке.
        if (!fs::exists("tasks.txt")) {
            if (fs::current_path().filename() == "bin" && fs::is_directory("../data"))
                fs::current_path("..");
            if (!fs::exists("tasks.txt") && fs::is_directory("data"))
                fs::current_path("data");
        }
    } catch (const fs::filesystem_error& error) {
        std::cerr << "Cannot access task directory: " << error.what() << '\n';
        return 1;
    }
    runMenu();
}
