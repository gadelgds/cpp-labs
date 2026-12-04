#include <windows.h>
#include <iostream>
#include <string>

int wmain(int argc, wchar_t* argv[]) {
    system("chcp 65001 > nul");
    // Родитель передаёт ровно один аргумент — числовое представление унаследованного HANDLE.
    if (argc != 2) {
        std::cout << "Запустите Child.exe через Parent.exe." << std::endl;
        return 1;
    }
    // Сначала проверяем преобразование аргумента, чтобы не передать некорректное значение ожиданию Windows.
    wchar_t* end = nullptr;
    unsigned long long number = wcstoull(argv[1], &end, 10);
    if (!end || *end || !number || static_cast<UINT_PTR>(number) != number) return 1;
    // UINT_PTR гарантированно вмещает адресный размер текущей сборки, после чего значение становится HANDLE.
    HANDLE parent = reinterpret_cast<HANDLE>(static_cast<UINT_PTR>(number));
    DWORD waitResult = WaitForSingleObject(parent, INFINITE);
    CloseHandle(parent);
    if (waitResult != WAIT_OBJECT_0) {
        std::cout << "Не удалось дождаться родителя." << std::endl;
        return 1;
    }
    // Читаем переменную только после выхода родителя: так вывод показывает неизменённую копию окружения потомка.
    wchar_t buffer[256] = {};
    DWORD len = GetEnvironmentVariableW(L"STUDENT_ID", buffer, 256);
    if (len == 0 || len >= 256) {
        std::cout << "Переменная отсутствует или слишком длинная." << std::endl;
        return 1;
    }
    // Преобразуем Unicode-строку в UTF-8 перед выводом через узкий std::cout.
    char valueUtf8[1024] = {};
    if (!WideCharToMultiByte(CP_UTF8, 0, buffer, -1, valueUtf8, sizeof(valueUtf8), nullptr, nullptr)) {
        std::cout << "Ошибка преобразования значения." << std::endl;
        return 1;
    }
    std::cout << "Child: после завершения родителя STUDENT_ID=" << valueUtf8 << std::endl;
    std::cout << "Потомок продолжает работу со своей копией окружения." << std::endl;
    system("pause");
    return 0;
}
