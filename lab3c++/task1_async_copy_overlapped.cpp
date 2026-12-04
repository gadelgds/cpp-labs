#include <windows.h>
#include <iostream>
#include <io.h>
#include <fcntl.h>
#include <iomanip>

const DWORD CHUNK_SIZE = 64 * 1024; // 64 КБ на один блок передачи

// Функция создания тестового файла заданного размера (в мегабайтах)
bool CreateDummyFile(const wchar_t* path, DWORD sizeMB) {
    // Файл разреженно задаётся нужной длины; содержимое не заполняется гигабайтом повторяющихся байтов.
    HANDLE hFile = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER liSize;
    liSize.QuadPart = (LONGLONG)sizeMB * 1024 * 1024;
    
    // Перемещаем указатель в конец будущего файла и фиксируем размер через SetEndOfFile.
    if (!SetFilePointerEx(hFile, liSize, NULL, FILE_BEGIN) || !SetEndOfFile(hFile)) {
        CloseHandle(hFile);
        return false;
    }
    CloseHandle(hFile);
    return true;
}

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    _setmode(_fileno(stdout), _O_U8TEXT);
    #endif

    const wchar_t* srcPath = L"source_large.dat";
    const wchar_t* dstPath = L"destination_copy.dat";

    std::wcout << L"=== АСИНХРОННОЕ КОПИРОВАНИЕ ФАЙЛА (OVERLAPPED + hEvent) ===" << std::endl;

    // Проверяем наличие исходного файла. Если нет — создаем демонстрационный файл 1024 МБ (1 ГБ)
    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(srcPath, &findData);
    if (hFind == INVALID_HANDLE_VALUE) {
        std::wcout << L"Создание тестового файла на 1024 МБ (1 ГБ)..." << std::endl;
        if (!CreateDummyFile(srcPath, 1024)) {
            std::wcout << L"Ошибка при создании тестового файла: " << GetLastError() << std::endl;
            return 1;
        }
        std::wcout << L"Тестовый файл успешно создан." << std::endl;
    } else {
        FindClose(hFind);
    }

    // Флаг FILE_FLAG_OVERLAPPED разрешает ReadFile принимать отдельную структуру с адресом операции.
    HANDLE hSrc = CreateFileW(
        srcPath,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED,
        NULL
    );
    if (hSrc == INVALID_HANDLE_VALUE) {
        std::wcout << L"Не удалось открыть исходный файл: " << GetLastError() << std::endl;
        return 1;
    }

    // CREATE_ALWAYS очищает прежнюю копию, чтобы повторный запуск записал новый полный результат.
    HANDLE hDst = CreateFileW(
        dstPath,
        GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_FLAG_OVERLAPPED,
        NULL
    );
    if (hDst == INVALID_HANDLE_VALUE) {
        std::wcout << L"Не удалось создать целевой файл: " << GetLastError() << std::endl;
        CloseHandle(hSrc);
        return 1;
    }

    // Получаем полный размер файла
    LARGE_INTEGER fileSize;
    if (!GetFileSizeEx(hSrc, &fileSize)) {
        std::wcout << L"Ошибка получения размера: " << GetLastError() << std::endl;
        CloseHandle(hSrc);
        CloseHandle(hDst);
        return 1;
    }
    std::wcout << L"Размер исходного файла: " << (fileSize.QuadPart / (1024 * 1024)) << L" МБ" << std::endl;

    // Каждая операция получает своё событие: по нему поток узнаёт о завершении именно этого запроса.
    HANDLE hReadEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    HANDLE hWriteEvent = CreateEventW(NULL, TRUE, FALSE, NULL);

    if (!hReadEvent || !hWriteEvent) {
        std::wcout << L"Не удалось создать события: " << GetLastError() << std::endl;
        if (hReadEvent) CloseHandle(hReadEvent);
        if (hWriteEvent) CloseHandle(hWriteEvent);
        CloseHandle(hSrc);
        CloseHandle(hDst);
        return 1;
    }

    char* buffer = new char[CHUNK_SIZE];

    OVERLAPPED ovRead;
    OVERLAPPED ovWrite;
    memset(&ovRead, 0, sizeof(ovRead));
    memset(&ovWrite, 0, sizeof(ovWrite));

    ovRead.hEvent = hReadEvent;
    ovWrite.hEvent = hWriteEvent;

    ULONGLONG currentOffset = 0;
    DWORD bytesTransferred = 0;
    bool success = true;

    std::wcout << L"Запуск асинхронного копирования блоками по " << (CHUNK_SIZE / 1024) << L" КБ..." << std::endl;

    while (currentOffset < (ULONGLONG)fileSize.QuadPart) {
        DWORD bytesToRead = CHUNK_SIZE;
        if (currentOffset + bytesToRead > (ULONGLONG)fileSize.QuadPart) {
            bytesToRead = (DWORD)(fileSize.QuadPart - currentOffset);
        }

        // В OVERLAPPED записываем 64-битное смещение блока, чтобы не менять общий указатель файла.
        ovRead.Offset = (DWORD)(currentOffset & 0xFFFFFFFF);
        ovRead.OffsetHigh = (DWORD)(currentOffset >> 32);
        ResetEvent(hReadEvent);

        // ReadFile может завершиться сразу или вернуть ERROR_IO_PENDING; в обоих случаях далее ждём событие.
        BOOL readRet = ReadFile(hSrc, buffer, bytesToRead, NULL, &ovRead);
        DWORD readError = readRet ? ERROR_SUCCESS : GetLastError();
        if (!readRet && readError != ERROR_IO_PENDING) {
            std::wcout << L"Ошибка при асинхронном чтении: " << readError << std::endl;
            success = false;
            break;
        }

        // До сигнала события буфер нельзя использовать для записи: чтение ещё может заполнять его.
        if (WaitForSingleObject(hReadEvent, INFINITE) != WAIT_OBJECT_0) {
            CancelIoEx(hSrc, &ovRead);
            GetOverlappedResult(hSrc, &ovRead, &bytesTransferred, TRUE);
            success = false;
            break;
        }
        if (!GetOverlappedResult(hSrc, &ovRead, &bytesTransferred, FALSE)) {
            std::wcout << L"Ошибка завершения чтения: " << GetLastError() << std::endl;
            success = false;
            break;
        }

        if (bytesTransferred == 0) { success = false; break; }
        DWORD bytesRead = bytesTransferred;

        // Записываем прочитанный блок по тому же смещению в копию.
        ovWrite.Offset = ovRead.Offset;
        ovWrite.OffsetHigh = ovRead.OffsetHigh;
        ResetEvent(hWriteEvent);

        // Запись также может завершиться позже; её статус и фактическое количество байтов проверяются отдельно.
        BOOL writeRet = WriteFile(hDst, buffer, bytesTransferred, NULL, &ovWrite);
        DWORD writeError = writeRet ? ERROR_SUCCESS : GetLastError();
        if (!writeRet && writeError != ERROR_IO_PENDING) {
            std::wcout << L"Ошибка при асинхронной записи: " << writeError << std::endl;
            success = false;
            break;
        }

        // Следующий блок не перезаписывает buffer, пока текущая запись не завершится.
        if (WaitForSingleObject(hWriteEvent, INFINITE) != WAIT_OBJECT_0) {
            CancelIoEx(hDst, &ovWrite);
            GetOverlappedResult(hDst, &ovWrite, &bytesTransferred, TRUE);
            success = false;
            break;
        }
        if (!GetOverlappedResult(hDst, &ovWrite, &bytesTransferred, FALSE) ||
            bytesTransferred == 0 || bytesTransferred > bytesRead) {
            std::wcout << L"Ошибка завершения записи или неполный результат." << std::endl;
            success = false;
            break;
        }

        currentOffset += bytesTransferred;

        // Вывод прогресса в консоль
        double percent = ((double)currentOffset / fileSize.QuadPart) * 100.0;
        std::wcout << L"\rПрогресс копирования: " << std::fixed << std::setprecision(1) << percent << L"% ("
                   << (currentOffset / (1024 * 1024)) << L" / " << (fileSize.QuadPart / (1024 * 1024)) << L" МБ)" << std::flush;
    }

    if (success && currentOffset == static_cast<ULONGLONG>(fileSize.QuadPart))
        std::wcout << L"\nКопирование успешно завершено!" << std::endl;
    else
        std::wcout << L"\nКопирование не завершено; файл назначения может быть неполным." << std::endl;

    // Освобождение ресурсов и закрытие дескрипторов
    CloseHandle(hReadEvent);
    CloseHandle(hWriteEvent);
    CloseHandle(hSrc);
    CloseHandle(hDst);
    delete[] buffer;

    return success && currentOffset == static_cast<ULONGLONG>(fileSize.QuadPart) ? 0 : 1;
}
