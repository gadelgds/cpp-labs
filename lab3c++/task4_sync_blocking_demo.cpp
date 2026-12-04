#include <windows.h> // Win32-функции для файлов, таймера, пауз и системной ошибки.
#include <conio.h>   // _kbhit и _getch читают нажатия клавиш без Enter.
#include <io.h>      // _fileno получает номер потока stdout.
#include <fcntl.h>   // _O_U16TEXT включает Unicode-режим для консольного вывода.
#include <iostream>  // std::wcout печатает широкие строки.
#include <string>    // std::wstring хранит путь к файлу.
#include <vector>    // std::vector создаёт буферы чтения и записи.

// Хранит имя автоматически созданного временного файла.
// При выходе из wmain деструктор удаляет этот файл.
struct TemporaryFile {
    wchar_t path[MAX_PATH] = {};
    ~TemporaryFile() { if (path[0]) DeleteFileW(path); }
};

// Создаёт тестовый файл размером 256 МиБ.
bool CreateTestFile(TemporaryFile& temp) {
    wchar_t directory[MAX_PATH] = {};
    // Узнаём расположение временной папки Windows.
    DWORD length = GetTempPathW(MAX_PATH, directory);
    // Получаем уникальное имя; GetTempFileNameW создаёт пустой файл с этим именем.
    if (!length || length >= MAX_PATH || !GetTempFileNameW(directory, L"io3", 0, temp.path)) return false;

    // CREATE_ALWAYS открывает файл с нулевой длиной, готовый к записи.
    HANDLE file = CreateFileW(temp.path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    // Буфер содержит 1 МиБ символов 'A'; 256 таких записей дадут 256 МиБ.
    std::vector<char> block(1024 * 1024, 'A');
    bool ok = true;
    for (int i = 0; i < 256; ++i) {
        DWORD written = 0;
        // Проверяем и успех WriteFile, и число фактически записанных байтов.
        if (!WriteFile(file, block.data(), static_cast<DWORD>(block.size()), &written, nullptr) ||
            written != block.size()) { ok = false; break; }
    }
    // Просим Windows сбросить накопленные данные файла перед чтением.
    if (ok && !FlushFileBuffers(file)) ok = false;
    CloseHandle(file);
    return ok;
}

int wmain(int argc, wchar_t* argv[]) {
    // Настраиваем широкую консоль, чтобы русские сообщения отображались корректно.
    _setmode(_fileno(stdout), _O_U16TEXT);

    // Допускается не больше одного аргумента: пути к файлу для чтения.
    if (argc > 2) {
        std::wcout << L"Использование: task4.exe [путь к файлу]\n";
        return 1;
    }

    // Если будет создан тестовый файл, temp удалит его при завершении программы.
    TemporaryFile temp;
    std::wstring filePath;
    if (argc == 2) {
        // Передан путь пользователя: программа читает этот файл и не удаляет его.
        filePath = argv[1];
    }
    else {
        // Без аргументов программа сама подготавливает файл для эксперимента.
        std::wcout << L"Создаём временный тестовый файл 256 МБ, подождите...\n" << std::flush;
        if (!CreateTestFile(temp)) {
            std::wcout << L"Не удалось создать тестовый файл; проверьте свободное место и права.\n";
            return 1;
        }
        filePath = temp.path;
        std::wcout << L"Тестовый файл: " << filePath << L"\n";
    }

    // R запускает чтение, Q завершает программу. Enter нажимать не требуется.
    std::wcout << L"Тики идут каждые 0,5 секунды. Нажмите R для чтения, Q для выхода.\n";
    int tick = 0;
    for (;;) {
        // Счётчик находится в главном потоке программы.
        std::wcout << L"Тик " << ++tick << L"\n" << std::flush;

        // Десять пауз по 50 мс дают примерно полсекунды между тиками.
        // Между паузами проверяем клавиатуру, не ожидая Enter.
        for (int i = 0; i < 10; ++i) {
            if (_kbhit()) {
                int key = _getch();
                // return завершает wmain; после этого temp удалит свой файл.
                if (key == 'q' || key == 'Q') return 0;

                if (key == 'r' || key == 'R') {
                    // OPEN_EXISTING открывает уже подготовленный файл только для чтения.
                    // FILE_FLAG_OVERLAPPED не указан, поэтому этот файловый дескриптор синхронный.
                    HANDLE file = CreateFileW(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (file == INVALID_HANDLE_VALUE) {
                        std::wcout << L"Ошибка открытия: " << GetLastError() << L"\n";
                        break;
                    }

                    // Один вызов ReadFile запрашивает не более 8 МиБ.
                    std::vector<char> buffer(8 * 1024 * 1024);
                    DWORD read = 0;
                    // ULONGLONG позволяет суммировать размер больших файлов.
                    ULONGLONG total = 0;
                    bool ok = true;

                    // Частота нужна, чтобы преобразовать счётчик QPC в миллисекунды.
                    LARGE_INTEGER freq, start, end;
                    QueryPerformanceFrequency(&freq);
                    QueryPerformanceCounter(&start);
                    std::wcout << L"Читаем файл синхронно; тики этого потока приостановлены.\n";

                    // Читаем последовательно до конца файла.
                    // Синхронный ReadFile ждёт завершения текущего чтения;
                    // пока он ждёт, этот же поток не может печатать новые тики.
                    for (;;) {
                        if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) {
                            std::wcout << L"Ошибка чтения: " << GetLastError() << L"\n";
                            ok = false;
                            break;
                        }
                        // Успешное чтение нуля байтов означает конец файла.
                        if (!read) break;
                        total += read;
                    }

                    // Снимаем конечное значение таймера и закрываем файл.
                    QueryPerformanceCounter(&end);
                    CloseHandle(file);

                    // QPC измеряет счётные единицы; деление на freq даёт секунды,
                    // умножение на 1000 переводит результат в миллисекунды.
                    std::wcout << (ok ? L"Прочитано " : L"До ошибки прочитано ") << total
                               << L" байт за " << 1000.0 * (end.QuadPart - start.QuadPart) / freq.QuadPart
                               << L" мс. Длительность зависит от диска и кэша.\n";

                    // Выходим только из внутреннего цикла проверки клавиш.
                    // Внешний цикл продолжит печатать тики.
                    break;
                }
            }
            Sleep(50);
        }
    }
}
