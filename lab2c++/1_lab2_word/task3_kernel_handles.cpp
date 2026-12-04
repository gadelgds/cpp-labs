#include <windows.h>
#include <iostream>
#include <iomanip>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    // 1. CreateFileW создаёт настоящий файловый объект ядра. CREATE_ALWAYS
    // очищает одноимённый тестовый файл, а DELETE_ON_CLOSE удалит его при
    // закрытии последнего дескриптора.
    HANDLE hFile = CreateFileW(
        L"temp_kernel_demo.tmp",
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
        NULL
    );

    // 2. Создаём событие с ручным сбросом, первоначально несигнальное.
    // Оно не используется для ожидания в этом примере: мы только печатаем HANDLE.
    HANDLE hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);

    // 3. Это псевдо-дескриптор текущего процесса, а не новая запись,
    // которую нужно закрывать как обычный HANDLE.
    HANDLE hProcess = GetCurrentProcess();

    std::cout << "=== Объекты ядра Windows и их дескрипторы ===" << std::endl;
    std::cout << "1. File Handle (CreateFile):          " << (void*)hFile    << " (UINT_PTR: " << (UINT_PTR)hFile    << ")" << std::endl;
    std::cout << "2. Event Handle (CreateEvent):        " << (void*)hEvent   << " (UINT_PTR: " << (UINT_PTR)hEvent   << ")" << std::endl;
    std::cout << "3. Current Process (GetCurrentProcess): " << (void*)hProcess << " (UINT_PTR: " << (UINT_PTR)hProcess << ")" << std::endl;

    // Закрываем созданные настоящие объекты. Значение INVALID_HANDLE_VALUE
    // у файла и NULL у события означают, что соответствующий вызов не удался.
    if (hFile != INVALID_HANDLE_VALUE) {
        CloseHandle(hFile);
    }
    if (hEvent != NULL) {
        CloseHandle(hEvent);
    }
    // GetCurrentProcess возвращает псевдо-дескриптор, его не закрывают.

    return 0;
}
