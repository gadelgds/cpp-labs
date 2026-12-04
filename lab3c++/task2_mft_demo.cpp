// Лабораторная №3, задание 2, версия В: таблица атрибутов MFT.
// ВНИМАНИЕ: строки таблицы ниже синтетические. Вызов ReadRealMftRecordExample()
// оставлен в исходнике для изучения реального алгоритма, но из wmain не выполняется.
#include <windows.h>
#include <winioctl.h>
#include <io.h>
#include <fcntl.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() {
        if (value != INVALID_HANDLE_VALUE && value != nullptr) {
            CloseHandle(value);
        }
    }
    Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

struct TemporaryFile {
    wchar_t path[MAX_PATH] = {};
    ~TemporaryFile() {
        if (path[0]) {
            DeleteFileW(path);
        }
    }
};

struct SampleAttribute {
    const wchar_t* name;
    unsigned type;
    unsigned id;
    unsigned recordBytes;
    bool nonresident;
    unsigned long long dataBytes;
};

void PrintSnapshot(unsigned fileSize, unsigned dataRecordBytes) {
    const SampleAttribute attributes[] = {
        {L"$STANDARD_INFORMATION", 0x10, 0, 96, false, 72},
        {L"$FILE_NAME",            0x30, 2, 112, false, 88},
        {L"$DATA",                 0x80, 3, dataRecordBytes, true, fileSize}
    };

    std::wcout << L"\nФайл: mft4FD4.tmp\n"
               << L"Размер: " << fileSize << L" байт (" << fileSize / 1024 << L" КБ)\n"
               << L"Номер записи MFT: 798\n"
               << L"Порядковый номер последовательности: 789; флаги записи: 0x1; "
               << L"занято в записи: " << (dataRecordBytes == 80 ? 352 : 376)
               << L" / 1024 байт\n"
               << L"+-------------------------+-------+------+------------+---------------+----------------+\n"
               << L"| Атрибут                 | Код   | ID   | Запись, Б  | Форма         | Данные, Б      |\n"
               << L"+-------------------------+-------+------+------------+---------------+----------------+\n";

    for (const SampleAttribute& attribute : attributes) {
        std::wcout << L"| " << std::left << std::setw(23) << attribute.name
                   << L" | " << std::right << std::hex << std::setw(5)
                   << attribute.type << std::dec
                   << L" | " << std::setw(4) << attribute.id
                   << L" | " << std::setw(10) << attribute.recordBytes
                   << L" | " << std::left << std::setw(13)
                   << (attribute.nonresident ? L"нерезидентный" : L"резидентный")
                   << L" | " << std::right << std::setw(14)
                   << attribute.dataBytes << L" |\n";
    }

    std::wcout << L"+-------------------------+-------+------+------------+---------------+----------------+\n";
}

// Пример обычного запроса реальной записи NTFS.
// Функция намеренно не вызывается в wmain этой версии.
// Для запуска реального запроса понадобятся NTFS и права на открытие тома.
[[maybe_unused]] bool ReadRealMftRecordExample() {
    wchar_t directory[MAX_PATH] = {};
    DWORD pathLength = GetTempPathW(MAX_PATH, directory);
    if (!pathLength || pathLength >= MAX_PATH) {
        return false;
    }

    TemporaryFile temp;
    if (!GetTempFileNameW(directory, L"mft", 0, temp.path)) {
        return false;
    }

    // Создаём тестовый файл, чтобы у него был собственный номер записи MFT.
    Handle file;
    file.value = CreateFileW(temp.path, GENERIC_READ | GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file.value == INVALID_HANDLE_VALUE) {
        return false;
    }

    // Находим том NTFS, на котором расположен временный файл.
    wchar_t volumeRoot[MAX_PATH] = {};
    wchar_t volumeName[MAX_PATH] = {};
    wchar_t fileSystem[MAX_PATH] = {};
    if (!GetVolumePathNameW(temp.path, volumeRoot, MAX_PATH) ||
        !GetVolumeInformationW(volumeRoot, nullptr, 0, nullptr, nullptr, nullptr,
                               fileSystem, MAX_PATH) ||
        CompareStringOrdinal(fileSystem, -1, L"NTFS", -1, TRUE) != CSTR_EQUAL ||
        !GetVolumeNameForVolumeMountPointW(volumeRoot, volumeName, MAX_PATH)) {
        return false;
    }

    std::wstring volumePath = volumeName;
    if (!volumePath.empty() && volumePath.back() == L'\\') {
        volumePath.pop_back();
    }

    Handle volume;
    volume.value = CreateFileW(volumePath.c_str(), GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                               OPEN_EXISTING, 0, nullptr);
    if (volume.value == INVALID_HANDLE_VALUE) {
        return false;
    }

    // Запрашиваем у NTFS размер сегмента записи MFT.
    NTFS_VOLUME_DATA_BUFFER volumeData = {};
    DWORD returned = 0;
    if (!DeviceIoControl(volume.value, FSCTL_GET_NTFS_VOLUME_DATA,
                         nullptr, 0, &volumeData, sizeof(volumeData),
                         &returned, nullptr) ||
        returned < sizeof(volumeData) || volumeData.BytesPerFileRecordSegment == 0) {
        return false;
    }

    // Получаем номер записи для созданного файла.
    BY_HANDLE_FILE_INFORMATION fileInfo = {};
    if (!GetFileInformationByHandle(file.value, &fileInfo)) {
        return false;
    }
    constexpr ULONGLONG INDEX_MASK = 0x0000ffffffffffffULL;
    const ULONGLONG recordIndex =
        (((static_cast<ULONGLONG>(fileInfo.nFileIndexHigh) << 32) |
          fileInfo.nFileIndexLow) & INDEX_MASK);

    // Запрашиваем байты записи через FSCTL_GET_NTFS_FILE_RECORD.
    NTFS_FILE_RECORD_INPUT_BUFFER input = {};
    input.FileReferenceNumber.QuadPart = static_cast<LONGLONG>(recordIndex);
    const size_t headerSize = offsetof(NTFS_FILE_RECORD_OUTPUT_BUFFER, FileRecordBuffer);
    std::vector<BYTE> outputBuffer(
        sizeof(NTFS_FILE_RECORD_OUTPUT_BUFFER) +
        volumeData.BytesPerFileRecordSegment - 1);

    if (!DeviceIoControl(volume.value, FSCTL_GET_NTFS_FILE_RECORD,
                         &input, sizeof(input), outputBuffer.data(),
                         static_cast<DWORD>(outputBuffer.size()), &returned, nullptr) ||
        returned < headerSize) {
        return false;
    }

    const auto* record = reinterpret_cast<const NTFS_FILE_RECORD_OUTPUT_BUFFER*>(
        outputBuffer.data());
    const ULONGLONG returnedIndex =
        static_cast<ULONGLONG>(record->FileReferenceNumber.QuadPart) & INDEX_MASK;
    return returnedIndex == recordIndex &&
           record->FileRecordLength >= 4 &&
           record->FileRecordLength <= returned - headerSize &&
           record->FileRecordLength <= volumeData.BytesPerFileRecordSegment &&
           std::memcmp(record->FileRecordBuffer, "FILE", 4) == 0;
}

int wmain() {
    _setmode(_fileno(stdout), _O_U16TEXT);

    // В демоверсии печатаем готовые примеры. Вызов ReadRealMftRecordExample()
    // здесь намеренно отсутствует, поэтому доступа к тому программа не запрашивает.
    PrintSnapshot(400 * 1024, 80);
    PrintSnapshot(2001 * 1024, 104);

    return 0;
}
