// Лабораторная работа №7, задание 2: чтение DACL файла.
// MSVC: cl /EHsc /utf-8 task2_dacl_audit.cpp advapi32.lib
// MinGW-w64: g++ -std=c++17 -municode task2_dacl_audit.cpp -o task2.exe -ladvapi32
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <io.h>
#include <fcntl.h>
#include <iostream>
#include <string>

struct TemporaryFile {
    // Временный пример удаляется автоматически, включая выход после ошибки.
    wchar_t path[MAX_PATH] = {};
    ~TemporaryFile() { if (path[0]) DeleteFileW(path); }
};

// Без аргумента создаём временный файл сами; его имя уникально для запуска.
bool CreateTestFile(TemporaryFile& temp) {
    // Создание происходит в системной временной папке с уникальным именем для данного запуска.
    wchar_t directory[MAX_PATH] = {};
    DWORD length = GetTempPathW(MAX_PATH, directory);
    if (!length || length >= MAX_PATH || !GetTempFileNameW(directory, L"acl", 0, temp.path)) return false;
    HANDLE file = CreateFileW(temp.path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const char content[] = "DACL audit test file\r\n";
    DWORD written = 0;
    BOOL ok = WriteFile(file, content, sizeof(content) - 1, &written, nullptr);
    CloseHandle(file);
    return ok && written == sizeof(content) - 1;
}

// Для обычных и callback ACE SID расположен после заголовка и маски.
// Для object ACE перед SID могут находиться один или два GUID.
PSID GetAceSid(ACE_HEADER* header, const wchar_t*& kind) {
    // Тип ACE определяет его структуру; для object ACE пропускаем необязательные GUID перед SID.
    switch (header->AceType) {
    case ACCESS_ALLOWED_ACE_TYPE:
    case ACCESS_ALLOWED_CALLBACK_ACE_TYPE:
        kind = L"Разрешающий";
        return &reinterpret_cast<ACCESS_ALLOWED_ACE*>(header)->SidStart;
    case ACCESS_DENIED_ACE_TYPE:
    case ACCESS_DENIED_CALLBACK_ACE_TYPE:
        kind = L"Запрещающий";
        return &reinterpret_cast<ACCESS_DENIED_ACE*>(header)->SidStart;
    case ACCESS_ALLOWED_OBJECT_ACE_TYPE:
    case ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE: {
        bool allow = header->AceType == ACCESS_ALLOWED_OBJECT_ACE_TYPE ||
                     header->AceType == ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE;
        kind = allow ? L"Разрешающий object ACE" : L"Запрещающий object ACE";
        auto* ace = reinterpret_cast<ACCESS_ALLOWED_OBJECT_ACE*>(header);
        BYTE* sid = reinterpret_cast<BYTE*>(&ace->ObjectType);
        if (ace->Flags & ACE_OBJECT_TYPE_PRESENT) sid += sizeof(GUID);
        if (ace->Flags & ACE_INHERITED_OBJECT_TYPE_PRESENT) sid += sizeof(GUID);
        return sid;
    }
    default:
        kind = L"Другой тип ACE";
        return nullptr;
    }
}

int wmain(int argc, wchar_t* argv[]) {
    // Можно передать свой путь; без аргумента программа сама создаёт временный файл для аудита.
    _setmode(_fileno(stdout), _O_U16TEXT);
    if (argc > 2) {
        std::wcout << L"Использование: task2.exe [путь к файлу]\n";
        return 1;
    }
    TemporaryFile temp;
    std::wstring path;
    if (argc > 1) path = argv[1];
    else {
        if (!CreateTestFile(temp)) {
            std::wcout << L"Не удалось создать временный тестовый файл.\n";
            return 1;
        }
        path = temp.path;
        std::wcout << L"Создан временный файл для проверки DACL.\n";
    }
    if (path.empty()) {
        std::wcout << L"Путь не указан.\n";
        return 1;
    }

    // Windows выделяет descriptor; dacl указывает внутрь него и остаётся действительным до LocalFree.
    PACL dacl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    DWORD status = GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION, nullptr, nullptr, &dacl, nullptr, &descriptor);
    if (status != ERROR_SUCCESS) {
        std::wcout << L"GetNamedSecurityInfoW: ошибка " << status << L"\n";
        return 1;
    }
    std::wcout << L"Файл: " << path << L"\n";
    if (!dacl) {
        std::wcout << L"DACL отсутствует (NULL): ограничений DACL на доступ нет.\n";
        LocalFree(descriptor);
        return 0;
    }

    ACL_SIZE_INFORMATION info = {};
    if (!GetAclInformation(dacl, &info, sizeof(info), AclSizeInformation)) {
        std::wcout << L"GetAclInformation: ошибка " << GetLastError() << L"\n";
        LocalFree(descriptor);
        return 1;
    }
    std::wcout << L"Записей ACE: " << info.AceCount << L"\n";
    if (info.AceCount == 0)
        std::wcout << L"Пустой DACL: записей, разрешающих доступ, нет.\n";

    bool failed = false;
    // Перебираем ACE в том порядке, в каком они находятся в DACL, и печатаем вид и SID каждой записи.
    for (DWORD i = 0; i < info.AceCount; ++i) {
        void* raw = nullptr;
        if (!GetAce(dacl, i, &raw)) {
            std::wcout << L"GetAce(" << i << L"): ошибка " << GetLastError() << L"\n";
            failed = true;
            continue;
        }
        auto* header = static_cast<ACE_HEADER*>(raw);
        const wchar_t* kind = nullptr;
        PSID sid = GetAceSid(header, kind);
        std::wcout << L"[" << i << L"] " << kind << L"; тип="
                   << static_cast<unsigned>(header->AceType) << L"; SID=";
        if (!sid) {
            std::wcout << L"не извлекается для этого типа ACE\n";
            continue;
        }
        LPWSTR sidText = nullptr;
        if (ConvertSidToStringSidW(sid, &sidText)) {
            std::wcout << sidText << L"\n";
            LocalFree(sidText);
        } else {
            std::wcout << L"ошибка " << GetLastError() << L"\n";
            failed = true;
        }
    }
    LocalFree(descriptor);
    return failed ? 1 : 0;
}
