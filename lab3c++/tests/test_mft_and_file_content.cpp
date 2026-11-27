// Тест вывода: подменяем запрос MFT синтетической записью; том не открывается.
#include <windows.h>
BOOL WINAPI FakeDeviceIoControl(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
#define DeviceIoControl FakeDeviceIoControl
#define wmain mft_file_program_main
#include "../task2_mft_and_file_content.cpp"
#undef wmain
#undef DeviceIoControl
#include <cassert>
#include <sstream>

// Восстанавливаем байты из второй таблицы и сравниваем с реальным файлом.
void CheckContent(const std::wstring& output, HANDLE file, DWORD size) {
    const std::wstring header = L"| Смещение, Б | Содержимое (символы)                                             |\n";
    size_t pos = output.find(header);
    assert(pos != std::wstring::npos);
    pos += header.size();
    std::string reconstructed;
    while (reconstructed.size() < size) {
        size_t end = output.find(L'\n', pos);
        assert(end != std::wstring::npos);
        size_t separator = output.find(L" | ", pos);
        assert(separator != std::wstring::npos && separator < end);
        size_t count = (std::min)(size_t(64), static_cast<size_t>(size) - reconstructed.size());
        for (size_t i = 0; i < count; ++i)
            reconstructed.push_back(static_cast<char>(output[separator + 3 + i]));
        pos = end + 1;
    }
    LARGE_INTEGER zero = {};
    assert(SetFilePointerEx(file, zero, nullptr, FILE_BEGIN));
    std::vector<char> actual(size);
    DWORD read = 0;
    assert(ReadFile(file, actual.data(), size, &read, nullptr) && read == size);
    assert(std::string(actual.begin(), actual.end()) == reconstructed);
}

static bool returnDifferentRecord = false;
BOOL WINAPI FakeDeviceIoControl(HANDLE, DWORD code, LPVOID input, DWORD, LPVOID output,
                                DWORD capacity, LPDWORD returned, LPOVERLAPPED) {
    if (code != FSCTL_GET_NTFS_FILE_RECORD) return FALSE;
    const DWORD recordLength = 256;
    const DWORD header = static_cast<DWORD>(offsetof(NTFS_FILE_RECORD_OUTPUT_BUFFER, FileRecordBuffer));
    if (capacity < header + recordLength) return FALSE;
    auto* in = static_cast<NTFS_FILE_RECORD_INPUT_BUFFER*>(input);
    auto* out = static_cast<NTFS_FILE_RECORD_OUTPUT_BUFFER*>(output);
    out->FileReferenceNumber.QuadPart = in->FileReferenceNumber.QuadPart + (returnDifferentRecord ? 1 : 0);
    out->FileRecordLength = recordLength;
    std::memset(out->FileRecordBuffer, 0, recordLength);
    std::memcpy(out->FileRecordBuffer, "FILE", 4);
    *returned = header + recordLength;
    return TRUE;
}

int main() {
    wchar_t program[] = L"task2b.exe", full[] = L"--full", shortMode[] = L"--preview";
    wchar_t* arguments[] = {program, full};
    bool preview = false;
    const wchar_t* folder = nullptr;
    assert(ParseArguments(1, arguments, preview, folder) && preview && !folder);
    assert(ParseArguments(2, arguments, preview, folder) && !preview && !folder);
    arguments[1] = shortMode;
    assert(ParseArguments(2, arguments, preview, folder) && preview && !folder);
    wchar_t directory[MAX_PATH] = {};
    assert(GetTempPathW(MAX_PATH, directory));
    TemporaryFile temp;
    assert(GetTempFileNameW(directory, L"mft", 0, temp.path));
    Handle file;
    file.value = CreateFileW(temp.path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                             nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(file.value != INVALID_HANDLE_VALUE);
    assert(WriteSize(file.value, 300));
    std::wostringstream result;
    std::wstreambuf* old = std::wcout.rdbuf(result.rdbuf());
    assert(PrintSnapshot(nullptr, file.value, 256, 42, temp.path, 300, false));
    std::wcout.rdbuf(old);
    assert(result.str().find(L"46 49 4C 45") != std::wstring::npos);
    assert(result.str().find(L"FILE_CONTENT_ABC") != std::wstring::npos);
    assert(result.str().find(L"Выведено 300 из 300") != std::wstring::npos);
    assert(result.str().find(L"Показано 256 из 256 байтов записи MFT") != std::wstring::npos);
    assert(result.str().find(L"000000F0") != std::wstring::npos);
    CheckContent(result.str(), file.value, 300);
    result.str(L""); result.clear();
    old = std::wcout.rdbuf(result.rdbuf());
    assert(PrintSnapshot(nullptr, file.value, 256, 42, temp.path, 300, true));
    std::wcout.rdbuf(old);
    assert(result.str().find(L"Выведено 256 из 300") != std::wstring::npos);
    assert(result.str().find(L"Показано 128 из 256 байтов записи MFT") != std::wstring::npos);
    assert(result.str().find(L"000000F0") == std::wstring::npos);
    for (DWORD size : {400U * 1024, 2001U * 1024}) {
        assert(WriteSize(file.value, size));
        result.str(L""); result.clear();
        old = std::wcout.rdbuf(result.rdbuf());
        assert(PrintSnapshot(nullptr, file.value, 256, 42, temp.path, size, false));
        std::wcout.rdbuf(old);
        CheckContent(result.str(), file.value, size);
    }
    returnDifferentRecord = true;
    assert(!PrintSnapshot(nullptr, file.value, 256, 42, temp.path, 300, false));
    return 0;
}
