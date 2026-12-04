#include <windows.h>
#include <iostream>
#include <string>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    std::cout << "=== САМОСТОЯТЕЛЬНО 2: ПРОЕЦИРОВАНИЕ ФАЙЛА С ФИКСИРОВАННЫМ СМЕЩЕНИЕМ ===" << std::endl;

    const wchar_t* filename = L"mapped_large_test.txt";

    // Windows требует выровнять смещение отображения по Allocation Granularity, а не только по размеру страницы.
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    DWORD allocGranularity = sysInfo.dwAllocationGranularity; // Обычно 65536 байт (64 КБ)

    std::cout << "Системная гранулярность выделения памяти (Allocation Granularity): "
              << allocGranularity << " байт (" << (allocGranularity / 1024) << " КБ)" << std::endl;

    // Создаём тестовый файл через CREATE_ALWAYS, чтобы повторный запуск начинался с известного состояния.
    HANDLE hFile = CreateFileW(
        filename,
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE) {
        std::cout << "Ошибка создания файла: " << GetLastError() << std::endl;
        return 1;
    }

    // Заполняем весь файл точками, затем заменяем участок в целевом блоке узнаваемым текстом.
    const DWORD totalFileSize = 4 * allocGranularity; // 256 КБ
    std::string fillData(totalFileSize, '.');

    // Размещаем маркер во 2-м блоке (смещение 2 * allocGranularity = 128 КБ)
    std::string secretMessage = "[СЕКРЕТНЫЙ ТЕКСТ НА СМЕЩЕНИИ 128 КБ]";
    size_t targetOffset = 2 * allocGranularity;
    memcpy(&fillData[targetOffset], secretMessage.c_str(), secretMessage.length());

    DWORD bytesWritten = 0;
    if (!WriteFile(hFile, fillData.data(), totalFileSize, &bytesWritten, NULL) || bytesWritten != totalFileSize) {
        std::cout << "Ошибка или неполная запись файла." << std::endl;
        CloseHandle(hFile);
        return 1;
    }

    // Объект проекции связывает файл с виртуальной памятью; PAGE_READONLY запрещает запись через отображение.
    HANDLE hMapping = CreateFileMappingW(
        hFile,
        NULL,
        PAGE_READONLY,
        0,
        0,
        NULL
    );

    if (hMapping == NULL) {
        std::cout << "Ошибка CreateFileMapping: " << GetLastError() << std::endl;
        CloseHandle(hFile);
        return 1;
    }

    // MapViewOfFile принимает старшие и младшие части смещения отдельно; само смещение должно быть выровнено.
    DWORD offsetLow = (DWORD)(targetOffset & 0xFFFFFFFF);
    DWORD offsetHigh = (DWORD)(((ULONGLONG)targetOffset >> 32) & 0xFFFFFFFF);
    SIZE_T viewSize = 1024; // Отображаем окно размером 1024 байта

    std::cout << "\nЗапрос проецирования участка файла:" << std::endl;
    std::cout << "  Смещение: " << targetOffset << " байт (кратно " << allocGranularity << ")" << std::endl;
    std::cout << "  Размер проецируемого окна: " << viewSize << " байт" << std::endl;

    // Отображаем окно ровно с targetOffset; размер окна выбирает, сколько байтов доступно по адресу pView.
    const char* pView = static_cast<const char*>(MapViewOfFile(
        hMapping,
        FILE_MAP_READ,
        offsetHigh,
        offsetLow,
        viewSize
    ));

    if (pView == NULL) {
        std::cout << "Ошибка MapViewOfFile: " << GetLastError() << std::endl;
    } else {
        std::cout << "  Успешно спроецировано по виртуальному адресу: " << (void*)pView << std::endl;

        // pView указывает на начало выбранного окна, поэтому отсюда читаем длину маркера.
        std::string readChunk(pView, secretMessage.length());
        std::cout << "  Прочитанные данные: \"" << readChunk << "\"" << std::endl;

        // Сначала снимаем представление, иначе область виртуальной памяти остаётся занятой.
        UnmapViewOfFile(pView);
        std::cout << "Окно проекции успешно размонтировано (UnmapViewOfFile)." << std::endl;
    }

    // Закрываем объект проекции и файл после того, как представление уже снято.
    CloseHandle(hMapping);
    CloseHandle(hFile);

    return 0;
}
