// Лабораторная №3, задание 2: чтение записи MFT одного файла.
// MSVC: cl /EHsc /utf-8 task2_mft_resident_theory.cpp
// MinGW-w64: g++ -std=c++17 -municode task2_mft_resident_theory.cpp -o task2.exe
// Запуск: task2.exe [папка_на_NTFS]  (обычно нужен терминал администратора).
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
    // Деструктор закрывает только действительный дескриптор, в том числе при раннем выходе из функции.
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() { if (value != INVALID_HANDLE_VALUE && value != nullptr) CloseHandle(value); }
    Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
struct TemporaryFile {
    // Временный файл удаляется автоматически после закрытия открытых дескрипторов.
    wchar_t path[MAX_PATH] = {};
    ~TemporaryFile() { if (path[0]) DeleteFileW(path); }
};

// Читаем поля по смещениям, не предполагая выравнивание указателя.
template<class T> bool ReadField(const BYTE* data, size_t size, size_t offset, T& result) {
    // Проверка через size - offset защищает и от чтения за концом, и от переполнения offset + sizeof(T).
    if (offset > size || sizeof(T) > size - offset) return false;
    std::memcpy(&result, data + offset, sizeof(T));
    return true;
}

const wchar_t* AttributeName(DWORD type) {
    switch (type) {
    case 0x10: return L"$STANDARD_INFORMATION";
    case 0x20: return L"$ATTRIBUTE_LIST";
    case 0x30: return L"$FILE_NAME";
    case 0x40: return L"$OBJECT_ID";
    case 0x50: return L"$SECURITY_DESCRIPTOR";
    case 0x60: return L"$VOLUME_NAME";
    case 0x70: return L"$VOLUME_INFORMATION";
    case 0x80: return L"$DATA";
    case 0x90: return L"$INDEX_ROOT";
    case 0xa0: return L"$INDEX_ALLOCATION";
    case 0xb0: return L"$BITMAP";
    case 0xc0: return L"$REPARSE_POINT";
    case 0xd0: return L"$EA_INFORMATION";
    case 0xe0: return L"$EA";
    default: return L"Другой атрибут";
    }
}

// Таблица строится по байтам настоящей записи, полученной от NTFS.
bool PrintRecord(const BYTE* record, size_t length) {
    // Запись MFT начинается с сигнатуры FILE; минимальная длина нужна для чтения полей заголовка.
    if (length < 24 || std::memcmp(record, "FILE", 4) != 0) {
        std::wcerr << L"Некорректная сигнатура или длина записи MFT.\n";
        return false;
    }
    WORD first = 0, sequence = 0, flags = 0;
    DWORD used = 0;
    if (!ReadField(record, length, 16, sequence) || !ReadField(record, length, 20, first) ||
        !ReadField(record, length, 22, flags) || !ReadField(record, length, 24, used) ||
        used > length || first < 24 || first >= used) {
        std::wcerr << L"Некорректный заголовок записи MFT.\n";
        return false;
    }
    std::wcout << L"Порядковый номер последовательности: " << sequence
               << L"; флаги записи: 0x" << std::hex << flags << std::dec
               << L"; занято в записи: " << used << L" / " << length << L" байт\n";
    std::wcout << L"+-------------------------+-------+------+------------+---------------+----------------+\n"
               << L"| Атрибут                 | Код   | ID   | Запись, Б  | Форма         | Данные, Б      |\n"
               << L"+-------------------------+-------+------+------------+---------------+----------------+\n";
    size_t pos = first;
    bool hasAttributeList = false;
    bool endMarker = false;
    while (pos < used) {
        // Каждый атрибут начинается с кода типа и собственной длины; длиной перемещаемся к следующему.
        DWORD type = 0, attrLength = 0;
        if (!ReadField(record, used, pos, type)) break;
        if (type == 0xffffffff) { endMarker = true; break; }
        if (!ReadField(record, used, pos + 4, attrLength) || attrLength < 24 ||
            attrLength > used - pos) {
            std::wcerr << L"Ошибка: повреждена длина атрибута MFT.\n";
            return false;
        }
        BYTE nonresident = record[pos + 8];
        WORD id = 0;
        if (nonresident > 1 || !ReadField(record, used, pos + 14, id)) return false;
        ULONGLONG dataSize = 0;
        if (nonresident) {
            // В нерезидентном атрибуте данные лежат вне MFT-записи; размер берётся из заголовка атрибута.
            if (attrLength < 64 || !ReadField(record, pos + attrLength, pos + 48, dataSize)) {
                std::wcerr << L"Некорректный нерезидентный атрибут.\n";
                return false;
            }
        } else {
            // В резидентном атрибуте полезное значение находится внутри самой записи после заголовка.
            DWORD residentSize = 0;
            WORD valueOffset = 0;
            if (!ReadField(record, pos + attrLength, pos + 16, residentSize) ||
                !ReadField(record, pos + attrLength, pos + 20, valueOffset) ||
                valueOffset > attrLength || residentSize > attrLength - valueOffset) {
                std::wcerr << L"Некорректный резидентный атрибут.\n";
                return false;
            }
            dataSize = residentSize;
        }
        std::wcout << L"| " << std::left << std::setw(23) << AttributeName(type)
                   << L" | " << std::right << std::hex << std::setw(5) << type << std::dec
                   << L" | " << std::right << std::setw(4) << id
                   << L" | " << std::setw(10) << attrLength
                   << L" | " << std::left << std::setw(13) << (nonresident ? L"нерезидентный" : L"резидентный")
                   << L" | " << std::right << std::setw(14) << dataSize << L" |\n";
        hasAttributeList = hasAttributeList || type == 0x20;
        pos += attrLength;
    }
    std::wcout << L"+-------------------------+-------+------+------------+---------------+----------------+\n";
    if (!endMarker) { std::wcerr << L"Не найден конец списка атрибутов.\n"; return false; }
    if (hasAttributeList)
        std::wcout << L"Есть $ATTRIBUTE_LIST: дополнительные записи MFT здесь не раскрыты.\n";
    return true;
}

// Записываем указанное количество байтов в один и тот же файл.
bool WriteSize(HANDLE file, DWORD size) {
    // Перезаписываем тот же временный файл с начала, чтобы номер записи MFT оставался тем же.
    LARGE_INTEGER zero = {};
    if (!SetFilePointerEx(file, zero, nullptr, FILE_BEGIN)) return false;
    std::vector<char> block(64 * 1024, 'A');
    DWORD total = 0;
    while (total < size) {
        DWORD requested = (std::min)(static_cast<DWORD>(block.size()), size - total);
        DWORD written = 0;
        if (!WriteFile(file, block.data(), requested, &written, nullptr) || written == 0) return false;
        total += written;
    }
    return SetEndOfFile(file) && FlushFileBuffers(file);
}

bool PrintSnapshot(HANDLE volume, DWORD recordSize, ULONGLONG recordIndex,
                   const wchar_t* path, DWORD size) {
    // Запрос FSCTL адресует запись по номеру, полученному для временного файла.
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
    // В старших битах ссылки NTFS хранит sequence number, поэтому для сверки индекса маскируем их.
    constexpr ULONGLONG INDEX_MASK = 0x0000ffffffffffffULL;
    if ((static_cast<ULONGLONG>(output->FileReferenceNumber.QuadPart) & INDEX_MASK) != recordIndex) {
        std::wcerr << L"NTFS вернула другую запись; вывод отменён.\n";
        return false;
    }
    if (output->FileRecordLength > returned - headerSize || output->FileRecordLength > recordSize) {
        std::wcerr << L"Некорректный размер записи в ответе NTFS.\n";
        return false;
    }
    std::wcout << L"\nФайл: " << path << L"\nРазмер: " << size << L" байт ("
               << (size / 1024) << L" КБ)\nНомер записи MFT: " << recordIndex << L"\n";
    return PrintRecord(output->FileRecordBuffer, output->FileRecordLength);
}

int wmain(int argc, wchar_t* argv[]) {
    // Устанавливаем Unicode-режим консоли, чтобы Windows-пути и русские сообщения печатались корректно.
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stderr), _O_U16TEXT);
    if (argc > 2) { std::wcerr << L"Использование: task2.exe [папка_на_NTFS]\n"; return 1; }
    wchar_t directory[MAX_PATH] = {};
    if (argc == 2) {
        DWORD n = GetFullPathNameW(argv[1], MAX_PATH, directory, nullptr);
        if (!n || n >= MAX_PATH) { std::wcerr << L"Неверный путь к папке.\n"; return 1; }
    } else {
        DWORD n = GetTempPathW(MAX_PATH, directory);
        if (!n || n >= MAX_PATH) {
            std::wcerr << L"Не удалось получить путь к временной папке.\n"; return 1;
        }
    }
    // Путь задаётся параметром или выбирается во временной папке; объект temp удалит файл при выходе.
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
    // FSCTL ниже относится к NTFS: на другом формате корректного ответа о записи MFT не будет.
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
    // Проверяем один объект до и после изменения: 400 КиБ и 2001 КиБ (больше 2000 КиБ).
    const DWORD sizes[] = {400 * 1024, 2001 * 1024};
    for (DWORD size : sizes) {
        if (!WriteSize(file.value, size)) {
            std::wcerr << L"Ошибка записи файла: " << GetLastError() << L"\n"; return 1;
        }
        if (!PrintSnapshot(volume.value, info.BytesPerFileRecordSegment, index, temp.path, size)) return 1;
    }
    std::wcout << L"\nОба снимка относятся к одному файлу. Временный файл будет удалён.\n";
    return 0;
}
