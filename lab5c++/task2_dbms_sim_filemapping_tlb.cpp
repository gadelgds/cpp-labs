#include <windows.h>
#include <iostream>
#include <io.h>
#include <fcntl.h>
#include <vector>
#include <random>

const DWORD FILE_SIZE_16MB = 16 * 1024 * 1024; // 16 МБ
const int NUM_OPERATIONS = 10000;              // 10 000 случайных модификаций

// Создаёт файл с известной последовательностью int, чтобы каждый запуск сравнивал одну и ту же исходную базу.
bool CreateDbBinaryFile(const wchar_t* path) {
    HANDLE hFile = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    const size_t intsPerBlock = 64 * 1024;
    std::vector<int> block(intsPerBlock);

    DWORD totalInts = FILE_SIZE_16MB / sizeof(int);
    DWORD writtenInts = 0;
    while (writtenInts < totalInts) {
        DWORD toWriteInts = min(intsPerBlock, totalInts - writtenInts);
        for (DWORD i = 0; i < toWriteInts; ++i) block[i] = static_cast<int>(writtenInts + i);
        DWORD writtenBytes = 0;
        if (!WriteFile(hFile, block.data(), toWriteInts * sizeof(int), &writtenBytes, NULL) ||
            writtenBytes != toWriteInts * sizeof(int)) {
            CloseHandle(hFile);
            return false;
        }
        writtenInts += toWriteInts;
    }
    CloseHandle(hFile);
    return true;
}

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    _setmode(_fileno(stdout), _O_U8TEXT);
    #endif

    const wchar_t* dbFile = L"database_16mb.bin";
    std::wcout << L"=== ПРАКТИКА №2: СИМУЛЯЦИЯ СУБД (СТАНДАРТНЫЙ I/O vs FILE MAPPING & TLB FLUSH) ===" << std::endl;

    std::wcout << L"1. Создание бинарного файла 16 МБ с массивом целых чисел (int)..." << std::endl;
    if (!CreateDbBinaryFile(dbFile)) { std::wcout << L"Ошибка создания файла.\n"; return 1; }

    // Список индексов готовится один раз и переиспользуется обоими режимами, поэтому обращения совпадают.
    std::mt19937 rng(1337);
    DWORD totalIntCount = FILE_SIZE_16MB / sizeof(int);
    std::vector<DWORD> randomIndices(NUM_OPERATIONS);
    for (int i = 0; i < NUM_OPERATIONS; ++i) {
        randomIndices[i] = rng() % totalIntCount;
    }

    LARGE_INTEGER freq, start, end;
    QueryPerformanceFrequency(&freq);

    // ==============================================================
    // Режим A на каждой итерации перемещает указатель файла, читает int, увеличивает его и записывает обратно.
    // ==============================================================
    std::wcout << L"\n2. Запуск Режима А (Стандартный I/O со системным кэшем): 10 000 операций..." << std::endl;
    HANDLE hFileA = CreateFileW(dbFile, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFileA == INVALID_HANDLE_VALUE) { std::wcout << L"Ошибка открытия файла.\n"; return 1; }

    QueryPerformanceCounter(&start);
    for (int i = 0; i < NUM_OPERATIONS; ++i) {
        LARGE_INTEGER offset;
        offset.QuadPart = (LONGLONG)randomIndices[i] * sizeof(int);

        int value = 0;
        DWORD bytesRead = 0;
        if (!SetFilePointerEx(hFileA, offset, NULL, FILE_BEGIN) ||
            !ReadFile(hFileA, &value, sizeof(int), &bytesRead, NULL) || bytesRead != sizeof(int)) {
            std::wcout << L"Ошибка чтения в режиме А.\n"; CloseHandle(hFileA); return 1;
        }

        // Изменяем прочитанное число; перед каждым чтением и записью указатель ставится на тот же offset.
        value += 1;

        DWORD bytesWritten = 0;
        if (!SetFilePointerEx(hFileA, offset, NULL, FILE_BEGIN) ||
            !WriteFile(hFileA, &value, sizeof(int), &bytesWritten, NULL) || bytesWritten != sizeof(int)) {
            std::wcout << L"Ошибка записи в режиме А.\n"; CloseHandle(hFileA); return 1;
        }
    }
    QueryPerformanceCounter(&end);
    CloseHandle(hFileA);

    double timeModeA = static_cast<double>(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart;
    std::wcout << L"   -> Время выполнения Режима А: " << timeModeA << L" мс" << std::endl;
    if (!CreateDbBinaryFile(dbFile)) { std::wcout << L"Ошибка восстановления исходного файла.\n"; return 1; }

    // ==============================================================
    // Режим B отображает окно вокруг выбранного int, меняет значение по адресу и снимает окно.
    // ==============================================================
    std::wcout << L"\n3. Запуск Режима Б (Ручное проецирование с UnmapViewOfFile): 10 000 операций..." << std::endl;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    DWORD allocGranularity = si.dwAllocationGranularity;
    const DWORD windowSize = 1024 * 1024; // Окно 1 МБ, обычно больше гранулярности 64 КБ.
    if (!allocGranularity || windowSize % allocGranularity != 0 || FILE_SIZE_16MB % windowSize != 0) {
        std::wcout << L"Размер окна несовместим с гранулярностью или размером файла.\n";
        return 1;
    }

    HANDLE hFileB = CreateFileW(dbFile, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFileB == INVALID_HANDLE_VALUE) { std::wcout << L"Ошибка открытия файла.\n"; return 1; }
    HANDLE hMappingB = CreateFileMappingW(hFileB, NULL, PAGE_READWRITE, 0, 0, NULL);
    if (!hMappingB) { std::wcout << L"Ошибка CreateFileMapping.\n"; CloseHandle(hFileB); return 1; }

    QueryPerformanceCounter(&start);
    for (int i = 0; i < NUM_OPERATIONS; ++i) {
        LONGLONG byteOffset = (LONGLONG)randomIndices[i] * sizeof(int);

        // Выравниваем начало окна вниз; смещение внутри окна затем указывает нужный элемент int.
        DWORD alignedOffsetLow = (DWORD)((byteOffset / windowSize) * windowSize);
        DWORD offsetWithinWindow = (DWORD)(byteOffset % windowSize);

        // MapViewOfFile получает смещение, кратное гранулярности, а окно содержит адресованное значение.
        char* pView = static_cast<char*>(MapViewOfFile(hMappingB, FILE_MAP_ALL_ACCESS, 0, alignedOffsetLow, windowSize));
        if (!pView) {
            std::wcout << L"Ошибка MapViewOfFile: " << GetLastError() << std::endl;
            CloseHandle(hMappingB); CloseHandle(hFileB); return 1;
        }
        int* pVal = reinterpret_cast<int*>(pView + offsetWithinWindow);
        *pVal += 1;
        if (!UnmapViewOfFile(pView)) {
            std::wcout << L"Ошибка UnmapViewOfFile: " << GetLastError() << std::endl;
            CloseHandle(hMappingB); CloseHandle(hFileB); return 1;
        }
    }
    QueryPerformanceCounter(&end);

    CloseHandle(hMappingB);
    CloseHandle(hFileB);

    double timeModeB = static_cast<double>(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart;
    std::wcout << L"   -> Время выполнения Режима Б: " << timeModeB << L" мс" << std::endl;

    // Таймер охватывает всю работу режима; отдельный аппаратный расход TLB по этим замерам не выделяется.
    std::wcout << L"\nИзмерено суммарное время, а не отдельно стоимость TLB flush." << std::endl;
    std::wcout << L"На результат влияют системные вызовы, отображения, обращения к страницам и кэш." << std::endl;

    return 0;
}
