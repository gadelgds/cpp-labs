// Лабораторная №3, задание 2, версия Б: байты записи MFT и содержимое файла.
// MSVC: cl /EHsc /utf-8 task2_mft_and_file_content.cpp /Fe:task2b.exe
// MinGW-w64: g++ -std=c++17 -municode task2_mft_and_file_content.cpp -o task2b.exe
// Запуск: task2b.exe [папка_на_NTFS] [--full]  (обычно нужен терминал администратора).
#include <windows.h>
#include <winioctl.h>
#include <io.h>
#include <fcntl.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

// Дескрипторы и временный файл освобождаются также при ошибках.
struct Handle {
    // RAII-обёртка закрывает открытый дескриптор и на обычном, и на аварийном пути.
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() { if (value != INVALID_HANDLE_VALUE && value != nullptr) CloseHandle(value); }
    Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
struct TemporaryFile {
    // Уникальный временный файл удаляется после завершения программы.
    wchar_t path[MAX_PATH] = {};
    ~TemporaryFile() { if (path[0]) DeleteFileW(path); }
};

// Записываем указанное количество байтов в один и тот же файл.
bool WriteSize(HANDLE file, DWORD size) {
    // Оба измерения выполняются над одним файлом: сначала смещаем указатель в начало и задаём новый конец.
    LARGE_INTEGER zero = {};
    if (!SetFilePointerEx(file, zero, nullptr, FILE_BEGIN)) return false;
    // Текстовый шаблон делает содержимое файла видимым и понятным.
    const std::string pattern = "FILE_CONTENT_ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789 ";
    std::vector<char> block(64 * 1024);
    for (size_t i = 0; i < block.size(); ++i) block[i] = pattern[i % pattern.size()];
    DWORD total = 0;
    while (total < size) {
        DWORD requested = (std::min)(static_cast<DWORD>(block.size()), size - total);
        DWORD written = 0;
        if (!WriteFile(file, block.data(), requested, &written, nullptr) || written == 0) return false;
        total += written;
    }
    return SetEndOfFile(file) && FlushFileBuffers(file);
}

// Печатаем два столбца с содержимым самого файла, считанным через ReadFile.
bool PrintFileContent(HANDLE file, DWORD size, bool preview) {
    // Это отдельное чтение содержимого через ReadFile; эти байты не являются байтами записи MFT.
    LARGE_INTEGER zero = {};
    if (!SetFilePointerEx(file, zero, nullptr, FILE_BEGIN)) return false;
    // В обычном режиме ограничиваем вывод первыми 256 байтами, --full читает весь файл.
    const DWORD limit = preview ? (std::min)(size, DWORD(256)) : size;
    char buffer[64];
    DWORD offset = 0;
    std::wcout << L"\nСОДЕРЖИМОЕ ФАЙЛА (прочитано через ReadFile):\n"
               << L"| Смещение, Б | Содержимое (символы)                                             |\n";
    while (offset < limit) {
        DWORD requested = (std::min)(static_cast<DWORD>(sizeof(buffer)), limit - offset);
        DWORD read = 0;
        if (!ReadFile(file, buffer, requested, &read, nullptr) || read != requested) return false;
        std::wcout << L"| " << std::right << std::setw(11) << offset << L" | ";
        std::wstring line;
        line.reserve(sizeof(buffer));
        for (DWORD i = 0; i < read; ++i) line.push_back(static_cast<wchar_t>(static_cast<unsigned char>(buffer[i])));
        line.append(sizeof(buffer) - read, L' ');
        std::wcout << line << L" |\n";
        offset += read;
    }
    std::wcout << L"Выведено " << offset << L" из " << size << L" байт содержимого файла.\n";
    if (preview && offset < size) std::wcout << L"Показано начало файла; --full выводит всё.\n";
    return static_cast<bool>(std::wcout);
}

// FSCTL возвращает базовую запись MFT; по умолчанию показываем её начало.
bool PrintSnapshot(HANDLE volume, HANDLE file, DWORD recordSize, ULONGLONG recordIndex,
                   const wchar_t* path, DWORD size, bool preview) {
    // Запрашиваем запись MFT файла, а после проверки номера отдельно показываем её байты.
    NTFS_FILE_RECORD_INPUT_BUFFER input = {};
    input.FileReferenceNumber.QuadPart = static_cast<LONGLONG>(recordIndex);
    const size_t headerSize = offsetof(NTFS_FILE_RECORD_OUTPUT_BUFFER, FileRecordBuffer);
    std::vector<BYTE> buffer(sizeof(NTFS_FILE_RECORD_OUTPUT_BUFFER) + recordSize - 1);
    DWORD returned = 0;
    if (!DeviceIoControl(volume, FSCTL_GET_NTFS_FILE_RECORD, &input, sizeof(input),
                         buffer.data(), static_cast<DWORD>(buffer.size()), &returned, nullptr)) {
        std::wcerr << L"FSCTL_GET_NTFS_FILE_RECORD: ошибка " << GetLastError() << L"\n";
        return false;
    }
    if (returned < headerSize) { std::wcerr << L"Ответ NTFS слишком короткий.\n"; return false; }
    auto* output = reinterpret_cast<NTFS_FILE_RECORD_OUTPUT_BUFFER*>(buffer.data());
    constexpr ULONGLONG INDEX_MASK = 0x0000ffffffffffffULL;
    if ((static_cast<ULONGLONG>(output->FileReferenceNumber.QuadPart) & INDEX_MASK) != recordIndex) {
        std::wcerr << L"NTFS вернула другую запись; вывод отменён.\n";
        return false;
    }
    if (output->FileRecordLength > returned - headerSize || output->FileRecordLength > recordSize ||
        output->FileRecordLength < 4 || std::memcmp(output->FileRecordBuffer, "FILE", 4) != 0) {
        std::wcerr << L"Некорректная запись MFT в ответе NTFS.\n";
        return false;
    }
    std::wcout << L"\nФайл: " << path << L"\nРазмер: " << size << L" байт ("
               << size / 1024 << L" КБ)\nНомер записи MFT: " << recordIndex << L"\n";
    std::wcout << L"\nБАЙТЫ ЗАПИСИ MFT: смещение и 16-ричные байты\n"
               << L"| Смещение | Байты записи MFT                                 |\n";
    // Для записи MFT в кратком режиме видны первые 128 байт; полный режим выводит всю запись.
    DWORD recordLimit = preview ? (std::min)(output->FileRecordLength, DWORD(128)) : output->FileRecordLength;
    for (DWORD offset = 0; offset < recordLimit; offset += 16) {
        std::wcout << L"| " << std::uppercase << std::hex << std::setw(8) << std::setfill(L'0') << offset << L" | ";
        DWORD rowSize = (std::min)(DWORD(16), recordLimit - offset);
        for (DWORD i = 0; i < rowSize; ++i)
            std::wcout << std::setw(2) << static_cast<unsigned>(output->FileRecordBuffer[offset + i]) << L' ';
        for (DWORD i = rowSize; i < 16; ++i) std::wcout << L"   ";
        std::wcout << L"|\n";
    }
    std::wcout << std::dec << std::nouppercase << std::setfill(L' ')
               << L"Показано " << recordLimit << L" из " << output->FileRecordLength << L" байтов записи MFT.\n";
    std::wcout << L"Содержимое нерезидентного файла читается отдельно и не является байтами самой записи MFT.\n";
    if (!PrintFileContent(file, size, preview)) {
        std::wcerr << L"Ошибка чтения или вывода содержимого файла: " << GetLastError() << L"\n";
        return false;
    }
    return true;
}

// Без параметров печатается только начало; --full включает полный вывод.
bool ParseArguments(int argc, wchar_t* argv[], bool& preview, const wchar_t*& folder) {
    // Аргументы можно передать в любом порядке: один путь и один из режимов --preview/--full.
    preview = true;
    folder = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::wstring(argv[i]) == L"--preview") preview = true;
        else if (std::wstring(argv[i]) == L"--full") preview = false;
        else if (!folder) folder = argv[i];
        else return false;
    }
    return true;
}

int wmain(int argc, wchar_t* argv[]) {
    // Переводим стандартные потоки в Unicode, чтобы корректно печатать русские строки и пути.
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stderr), _O_U16TEXT);
    bool preview;
    const wchar_t* folder;
    if (!ParseArguments(argc, argv, preview, folder)) {
        std::wcerr << L"Использование: task2b.exe [папка_на_NTFS] [--full]\n";
        return 1;
    }
    wchar_t directory[MAX_PATH] = {};
    if (folder) {
        DWORD n = GetFullPathNameW(folder, MAX_PATH, directory, nullptr);
        if (!n || n >= MAX_PATH) { std::wcerr << L"Неверный путь к папке.\n"; return 1; }
    } else {
        DWORD n = GetTempPathW(MAX_PATH, directory);
        if (!n || n >= MAX_PATH) {
            std::wcerr << L"Не удалось получить путь к временной папке.\n"; return 1;
        }
    }
    // Временный файл создаётся автоматически и удалится деструктором TemporaryFile.
    TemporaryFile temp;
    if (!GetTempFileNameW(directory, L"mft", 0, temp.path)) {
        std::wcerr << L"Не удалось создать временный файл: " << GetLastError() << L"\n"; return 1;
    }
    Handle file;
    file.value = CreateFileW(temp.path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file.value == INVALID_HANDLE_VALUE) {
        std::wcerr << L"Открытие файла: ошибка " << GetLastError() << L"\n"; return 1;
    }
    wchar_t root[MAX_PATH] = {}, fsName[MAX_PATH] = {}, volumeName[MAX_PATH] = {};
    if (!GetVolumePathNameW(temp.path, root, MAX_PATH) ||
        !GetVolumeInformationW(root, nullptr, 0, nullptr, nullptr, nullptr, fsName, MAX_PATH)) {
        std::wcerr << L"Не удалось определить файловую систему: " << GetLastError() << L"\n"; return 1;
    }
    if (_wcsicmp(fsName, L"NTFS") != 0) {
        std::wcerr << L"Нужен локальный том NTFS; обнаружено: " << fsName << L"\n"; return 1;
    }
    if (!GetVolumeNameForVolumeMountPointW(root, volumeName, MAX_PATH)) {
        std::wcerr << L"Не удалось получить имя тома: " << GetLastError() << L"\n"; return 1;
    }
    std::wstring volumePath = volumeName;
    if (!volumePath.empty() && volumePath.back() == L'\\') volumePath.pop_back();
    Handle volume;
    volume.value = CreateFileW(volumePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, 0, nullptr);
    if (volume.value == INVALID_HANDLE_VALUE) {
        std::wcerr << L"Не удалось открыть том: " << GetLastError()
                   << L". Запустите терминал от администратора.\n"; return 1;
    }
    NTFS_VOLUME_DATA_BUFFER info = {};
    DWORD returned = 0;
    if (!DeviceIoControl(volume.value, FSCTL_GET_NTFS_VOLUME_DATA, nullptr, 0,
                         &info, sizeof(info), &returned, nullptr) ||
        returned < sizeof(info) || info.BytesPerFileRecordSegment == 0 ||
        info.BytesPerFileRecordSegment > 1024 * 1024) {
        std::wcerr << L"Не удалось получить размер записи NTFS; код " << GetLastError() << L"\n"; return 1;
    }
    BY_HANDLE_FILE_INFORMATION fileInfo = {};
    if (!GetFileInformationByHandle(file.value, &fileInfo)) {
        std::wcerr << L"Не удалось получить ID файла: " << GetLastError() << L"\n"; return 1;
    }
    constexpr ULONGLONG INDEX_MASK = 0x0000ffffffffffffULL;
    ULONGLONG index = ((static_cast<ULONGLONG>(fileInfo.nFileIndexHigh) << 32) |
                        fileInfo.nFileIndexLow) & INDEX_MASK;
    // Записываем два размера в один файл, чтобы сравнить снимки одной и той же записи MFT.
    const DWORD sizes[] = {400 * 1024, 2001 * 1024};
    for (DWORD size : sizes) {
        if (!WriteSize(file.value, size)) {
            std::wcerr << L"Ошибка записи файла: " << GetLastError() << L"\n"; return 1;
        }
        if (!PrintSnapshot(volume.value, file.value, info.BytesPerFileRecordSegment, index, temp.path, size, preview)) return 1;
    }
    std::wcout << L"\nОба снимка относятся к одному файлу. Временный файл будет удалён.\n";
    return 0;
}
