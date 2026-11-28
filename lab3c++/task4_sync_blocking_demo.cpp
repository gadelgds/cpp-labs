#include <windows.h>
#include <conio.h>
#include <io.h>
#include <fcntl.h>
#include <iostream>
#include <string>
#include <vector>

struct TemporaryFile {
    wchar_t path[MAX_PATH] = {};
    ~TemporaryFile() { if (path[0]) DeleteFileW(path); }
};

// Тестовый файл создаётся в уникальном временном имени и очищается при выходе.
bool CreateTestFile(TemporaryFile& temp) {
    wchar_t directory[MAX_PATH] = {};
    DWORD length = GetTempPathW(MAX_PATH, directory);
    if (!length || length >= MAX_PATH || !GetTempFileNameW(directory, L"io3", 0, temp.path)) return false;
    HANDLE file = CreateFileW(temp.path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    std::vector<char> block(1024 * 1024, 'A');
    bool ok = true;
    for (int i = 0; i < 256; ++i) {
        DWORD written = 0;
        if (!WriteFile(file, block.data(), static_cast<DWORD>(block.size()), &written, nullptr) ||
            written != block.size()) { ok = false; break; }
    }
    if (ok && !FlushFileBuffers(file)) ok = false;
    CloseHandle(file);
    return ok;
}

int wmain(int argc, wchar_t* argv[]) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    if (argc > 2) {
        std::wcout << L"Использование: task4.exe [путь к файлу]\n";
        return 1;
    }
    TemporaryFile temp;
    std::wstring filePath;
    if (argc == 2) filePath = argv[1];
    else {
        std::wcout << L"Создаём временный тестовый файл 256 МБ, подождите...\n" << std::flush;
        if (!CreateTestFile(temp)) {
            std::wcout << L"Не удалось создать тестовый файл; проверьте свободное место и права.\n";
            return 1;
        }
        filePath = temp.path;
        std::wcout << L"Тестовый файл: " << filePath << L"\n";
    }
    std::wcout << L"Тики идут каждые 0,5 секунды. Нажмите R для чтения, Q для выхода.\n";
    int tick = 0;
    for (;;) {
        std::wcout << L"Тик " << ++tick << L"\n" << std::flush;
        // В течение полусекунды слушаем клавиатуру, не прекращая цикл тиков.
        for (int i = 0; i < 10; ++i) {
            if (_kbhit()) {
                int key = _getch();
                if (key == 'q' || key == 'Q') return 0;
                if (key == 'r' || key == 'R') {
                    HANDLE file = CreateFileW(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (file == INVALID_HANDLE_VALUE) {
                        std::wcout << L"Ошибка открытия: " << GetLastError() << L"\n";
                        break;
                    }
                    std::vector<char> buffer(8 * 1024 * 1024);
                    DWORD read = 0;
                    ULONGLONG total = 0;
                    bool ok = true;
                    LARGE_INTEGER freq, start, end;
                    QueryPerformanceFrequency(&freq);
                    QueryPerformanceCounter(&start);
                    std::wcout << L"Читаем файл синхронно; тики этого потока приостановлены.\n";
                    for (;;) {
                        if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) {
                            std::wcout << L"Ошибка чтения: " << GetLastError() << L"\n";
                            ok = false;
                            break;
                        }
                        if (!read) break;
                        total += read;
                    }
                    QueryPerformanceCounter(&end);
                    CloseHandle(file);
                    std::wcout << (ok ? L"Прочитано " : L"До ошибки прочитано ") << total
                               << L" байт за " << 1000.0 * (end.QuadPart - start.QuadPart) / freq.QuadPart
                               << L" мс. Длительность зависит от диска и кэша.\n";
                    break;
                }
            }
            Sleep(50);
        }
    }
}
