#include <windows.h>
#include <iostream>
#include <io.h>
#include <fcntl.h>
#include <vector>
#include <random>

const DWORD FILE_SIZE_10MB = 10 * 1024 * 1024; // 10 МБ

// Создаёт одинаковый по содержимому тестовый файл; фиксированный seed делает набор букв повторяемым.
bool GenerateRandomFile(const wchar_t* path, DWORD sizeBytes) {
    HANDLE hFile = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    const DWORD chunkSize = 64 * 1024;
    std::vector<char> buffer(chunkSize);
    std::mt19937 rng(42);
    for (size_t i = 0; i < chunkSize; ++i) buffer[i] = static_cast<char>('A' + (rng() % 26));

    DWORD writtenTotal = 0;
    while (writtenTotal < sizeBytes) {
        DWORD toWrite = min(chunkSize, sizeBytes - writtenTotal);
        DWORD written = 0;
        if (!WriteFile(hFile, buffer.data(), toWrite, &written, NULL) || written == 0) {
            CloseHandle(hFile);
            return false;
        }
        writtenTotal += written;
    }
    CloseHandle(hFile);
    return true;
}

// Читает файл целыми блоками и возвращает длительность; -1 означает ошибку открытия или чтения.
double BenchmarkReading(const wchar_t* path, DWORD flags, void* buffer, DWORD readChunkSize) {
    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, flags, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return -1.0;

    LARGE_INTEGER freq, start, end;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);

    DWORD bytesRead = 0;
    DWORD totalRead = 0;
    while (totalRead < FILE_SIZE_10MB) {
        if (!ReadFile(hFile, buffer, readChunkSize, &bytesRead, NULL) || bytesRead == 0) {
            CloseHandle(hFile);
            return -1.0;
        }
        totalRead += bytesRead;
    }

    QueryPerformanceCounter(&end);
    CloseHandle(hFile);

    return static_cast<double>(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart;
}

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    _setmode(_fileno(stdout), _O_U8TEXT);
    #endif

    const wchar_t* testFile = L"test_direct_io_10mb.dat";
    std::wcout << L"=== ПРАКТИКА №1: НЕБУФЕРИЗИРОВАННЫЙ ВВОД-ВЫВОД (NO_BUFFERING) ===" << std::endl;

    std::wcout << L"1. Создание тестового файла 10 МБ со случайными данными..." << std::endl;
    if (!GenerateRandomFile(testFile, FILE_SIZE_10MB)) {
        std::wcout << L"Не удалось создать тестовый файл." << std::endl;
        return 1;
    }
    wchar_t fullPath[MAX_PATH] = {}, volumeRoot[MAX_PATH] = {};
    DWORD sectorsPerCluster = 0, sectorSize = 0, freeClusters = 0, totalClusters = 0;
    DWORD pathLength = GetFullPathNameW(testFile, MAX_PATH, fullPath, nullptr);
    if (!pathLength || pathLength >= MAX_PATH || !GetVolumePathNameW(fullPath, volumeRoot, MAX_PATH) ||
        !GetDiskFreeSpaceW(volumeRoot, &sectorsPerCluster, &sectorSize, &freeClusters, &totalClusters) || !sectorSize) {
        std::wcout << L"Не удалось определить размер логического сектора." << std::endl;
        return 1;
    }
    std::wcout << L"Логический сектор тома: " << sectorSize << L" байт." << std::endl;

    // 2. Намеренно нарушаем условия небуферизированного чтения: стековый адрес и длина 1000 не гарантируют выравнивание.
    std::wcout << L"\n2. Попытка чтения в невыровненный буфер (char unalignedBuf[1000])..." << std::endl;
    HANDLE hDirect = CreateFileW(testFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                 FILE_FLAG_NO_BUFFERING, NULL);

    if (hDirect != INVALID_HANDLE_VALUE) {
        char unalignedBuf[1000]; // Адрес может не быть выровнен, длина не кратна типичным секторам.
        DWORD bytesRead = 0;
        BOOL result = ReadFile(hDirect, unalignedBuf, sizeof(unalignedBuf), &bytesRead, NULL);
        if (!result) {
            DWORD err = GetLastError();
            std::wcout << L"   [ОШИБКА ПОЛУЧЕНА]: ReadFile вернул FALSE, GetLastError() = " << err << std::endl;
            if (err == ERROR_INVALID_PARAMETER) {
                std::wcout << L"   -> Код 87: размер 1000 или адрес буфера не удовлетворяет требованиям выравнивания." << std::endl;
            }
        }
        CloseHandle(hDirect);
    }

    // 3. VirtualAlloc возвращает выровненный адрес; дополнительно проверяем кратность размеру сектора данного тома.
    std::wcout << L"\n3. Выделение выровненного буфера через VirtualAlloc (64 КБ)..." << std::endl;
    const DWORD alignedChunkSize = 64 * 1024; // 64 КБ (кратно 4096)
    if (alignedChunkSize % sectorSize != 0 || FILE_SIZE_10MB % sectorSize != 0) {
        std::wcout << L"Размер блока или файла не кратен логическому сектору." << std::endl;
        return 1;
    }
    void* alignedBuffer = VirtualAlloc(NULL, alignedChunkSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    if (!alignedBuffer) {
        std::wcout << L"Ошибка VirtualAlloc!" << std::endl;
        return 1;
    }
    std::wcout << L"   Адрес буфера: " << alignedBuffer
               << L" (остаток по логическому сектору: " << ((UINT_PTR)alignedBuffer % sectorSize) << L")" << std::endl;
    if ((UINT_PTR)alignedBuffer % sectorSize != 0) {
        std::wcout << L"Буфер не выровнен по логическому сектору этого тома." << std::endl;
        VirtualFree(alignedBuffer, 0, MEM_RELEASE);
        return 1;
    }

    // 4. Одинаковый файл читается сначала через системный кэш, затем с FILE_FLAG_NO_BUFFERING.
    std::wcout << L"\n4. Сравнение производительности чтения 10 МБ (QueryPerformanceCounter):" << std::endl;

    // Тест A использует обычный ввод-вывод; блок и буфер остаются выровненными и в этом режиме.
    double timeCached = BenchmarkReading(testFile, FILE_ATTRIBUTE_NORMAL, alignedBuffer, alignedChunkSize);
    std::wcout << L"   А) Стандартное чтение (с системным кэшем):  " << timeCached << L" мс" << std::endl;

    // Тест Б минует системный файловый кэш; результат всё равно зависит от устройства и прогретого кэша диска.
    double timeDirect = BenchmarkReading(testFile, FILE_FLAG_NO_BUFFERING, alignedBuffer, alignedChunkSize);
    std::wcout << L"   Б) Прямое чтение (без промежуточного кэша): " << timeDirect << L" мс" << std::endl;
    std::wcout << L"Кэшированный тест выполнялся первым; время зависит от кэша. -1 означает ошибку чтения." << std::endl;

    // Освобождение памяти
    VirtualFree(alignedBuffer, 0, MEM_RELEASE);

    return timeCached < 0 || timeDirect < 0 ? 1 : 0;
}
