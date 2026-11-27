#include <windows.h>
#include <iostream>
#include <io.h>
#include <fcntl.h>

bool investigateFile(const wchar_t* fileName, DWORD bytesToWrite) {
    HANDLE hFile = CreateFileW(
        fileName,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE) {
        std::wcout << L"Ошибка создания файла: " << GetLastError() << std::endl;
        return false;
    }

    char* buffer = new char[bytesToWrite];
    memset(buffer, 'A', bytesToWrite);

    DWORD bytesWritten = 0;
    BOOL writeOk = WriteFile(hFile, buffer, bytesToWrite, &bytesWritten, NULL);
    DWORD writeError = writeOk ? ERROR_SUCCESS : GetLastError();
    delete[] buffer;
    if (!writeOk || bytesWritten != bytesToWrite) {
        std::wcout << L"Ошибка или неполная запись: " << writeError << std::endl;
        CloseHandle(hFile);
        return false;
    }

    // Запрашиваем у файловой системы сведения о выделенном размере.
    // FILE_STANDARD_INFO.AllocationSize — это реальный выделенный размер:
    // Поле отражает выделение, сообщённое файловой системой. Его значение
    // и связь с физическим объёмом зависят от файловой системы и типа файла.
    // Запрос делается по открытому хэндлу, до CloseHandle.
    FILE_STANDARD_INFO stdInfo = {};
    LONGLONG physicalSize = -1;
    if (GetFileInformationByHandleEx(hFile, FileStandardInfo, &stdInfo, sizeof(stdInfo))) {
        physicalSize = stdInfo.AllocationSize.QuadPart;
    } else {
        std::wcout << L"Ошибка GetFileInformationByHandleEx: " << GetLastError() << std::endl;
        CloseHandle(hFile);
        return false;
    }

    CloseHandle(hFile);

    // Для обычного файла GetCompressedFileSizeW возвращает его размер;
    // для сжатых и разреженных файлов значение имеет другой смысл.
    DWORD highSize = 0;
    SetLastError(ERROR_SUCCESS);
    DWORD compressedSize = GetCompressedFileSizeW(fileName, &highSize);
    DWORD compressedError = compressedSize == INVALID_FILE_SIZE ? GetLastError() : ERROR_SUCCESS;

    std::wcout << L"Файл: " << fileName << std::endl;
    std::wcout << L"  Записано данных: " << bytesWritten << L" байт." << std::endl;
    std::wcout << L"  AllocationSize (по данным файловой системы): " << physicalSize << L" байт." << std::endl;
    if (compressedError == ERROR_SUCCESS) {
        ULONGLONG fullSize = (static_cast<ULONGLONG>(highSize) << 32) | compressedSize;
        std::wcout << L"  GetCompressedFileSizeW: " << fullSize << L" байт." << std::endl;
    } else std::wcout << L"  Ошибка GetCompressedFileSizeW: " << compressedError << std::endl;
    std::wcout << L"--------------------------------------------------" << std::endl;
    return compressedError == ERROR_SUCCESS;
}

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    _setmode(_fileno(stdout), _O_U8TEXT);
    #endif

    std::wcout << L"=== ИССЛЕДОВАНИЕ ФИЗИЧЕСКОГО РАЗМЕРА ФАЙЛА ВНЕ ТАБЛИЦЫ MFT ===" << std::endl;

    bool smallOk = investigateFile(L"small_file.txt", 200);
    bool largeOk = investigateFile(L"large_file.txt", 2000);

    return smallOk && largeOk ? 0 : 1;
}
