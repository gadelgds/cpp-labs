#include <windows.h>
#include <conio.h>
#include <io.h>
#include <fcntl.h>
#include <iostream>
#include <vector>

int wmain(int argc, wchar_t* argv[]) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    if (argc != 2) {
        std::wcout << L"Использование: task4.exe \"путь к большому файлу\"\n";
        return 1;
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
                    HANDLE file = CreateFileW(argv[1], GENERIC_READ, FILE_SHARE_READ,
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
