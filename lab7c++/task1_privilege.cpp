// Лабораторная работа №7, задание 1: безопасный опыт с SeDebugPrivilege.
// MSVC: cl /EHsc /utf-8 task1_privilege.cpp advapi32.lib
// MinGW-w64: g++ -std=c++17 -municode task1_privilege.cpp -o task1.exe -ladvapi32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <iostream>
#include <string>
#include <vector>

// Меняет состояние одной привилегии. Код 1300 тоже означает неуспех.
DWORD SetPrivilege(HANDLE token, LUID luid, DWORD attributes) {
    // AdjustTokenPrivileges может вернуть успех, хотя токен не содержит привилегию; проверяем второй код отдельно.
    TOKEN_PRIVILEGES requested = {};
    requested.PrivilegeCount = 1;
    requested.Privileges[0].Luid = luid;
    requested.Privileges[0].Attributes = attributes;
    if (!AdjustTokenPrivileges(token, FALSE, &requested, 0, nullptr, nullptr))
        return GetLastError();
    return GetLastError(); // Возможны ERROR_SUCCESS и ERROR_NOT_ALL_ASSIGNED.
}

// Получает исходные атрибуты привилегии, чтобы восстановить их в конце.
bool FindPrivilege(HANDLE token, LUID luid, bool& found, DWORD& attributes) {
    // Первый запрос узнаёт нужный размер буфера, второй получает список привилегий токена.
    DWORD bytes = 0;
    GetTokenInformation(token, TokenPrivileges, nullptr, 0, &bytes);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return false;
    std::vector<BYTE> buffer(bytes);
    if (!GetTokenInformation(token, TokenPrivileges, buffer.data(), bytes, &bytes)) return false;
    auto* list = reinterpret_cast<TOKEN_PRIVILEGES*>(buffer.data());
    found = false;
    for (DWORD i = 0; i < list->PrivilegeCount; ++i) {
        const auto& p = list->Privileges[i];
        if (p.Luid.LowPart == luid.LowPart && p.Luid.HighPart == luid.HighPart) {
            found = true;
            attributes = p.Attributes;
            break;
        }
    }
    return true;
}

// Повторно открывает тестовый процесс: права проверяются по его DACL.
bool TryOpen(DWORD pid, const wchar_t* label) {
    // Проверяется доступ только к дочернему тестовому процессу, созданному этой программой.
    HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!process) {
        std::wcout << label << L": отказ, код " << GetLastError() << L"\n";
        return false;
    }
    std::wcout << label << L": доступ получен\n";
    CloseHandle(process);
    return true;
}

int wmain(int argc, wchar_t* argv[]) {
    // Запущенный самой программой дочерний экземпляр служит контролируемой целью проверки доступа.
    if (argc == 2 && std::wstring(argv[1]) == L"--child") return 0;
    _setmode(_fileno(stdout), _O_U16TEXT);
    std::wcout << L"=== ПРИВИЛЕГИЯ SeDebugPrivilege ===\n";

    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_ADJUST_PRIVILEGES, &token)) {
        std::wcout << L"OpenProcessToken: ошибка " << GetLastError() << L"\n";
        return 1;
    }
    LUID luid = {};
    if (!LookupPrivilegeValueW(nullptr, L"SeDebugPrivilege", &luid)) {
        std::wcout << L"LookupPrivilegeValueW: ошибка " << GetLastError() << L"\n";
        CloseHandle(token);
        return 1;
    }
    bool found = false;
    DWORD original = 0;
    if (!FindPrivilege(token, luid, found, original)) {
        std::wcout << L"GetTokenInformation: ошибка " << GetLastError() << L"\n";
        CloseHandle(token);
        return 1;
    }
    std::wcout << (found ? L"Привилегия присутствует в токене.\n" :
                            L"Привилегии нет в токене. Включить её нельзя.\n");

    // Пустой DACL задаёт тестовую ситуацию; опыт не открывает и не меняет чужие процессы.
    ACL acl = {};
    SECURITY_DESCRIPTOR sd = {};
    if (!InitializeAcl(&acl, sizeof(acl), ACL_REVISION) ||
        !InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorDacl(&sd, TRUE, &acl, FALSE)) {
        std::wcout << L"Создание DACL: ошибка " << GetLastError() << L"\n";
        CloseHandle(token);
        return 1;
    }
    wchar_t executable[32768];
    DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768) {
        std::wcout << L"Не удалось получить полный путь к программе.\n";
        CloseHandle(token);
        return 1;
    }
    std::wstring command = L"\"" + std::wstring(executable) + L"\" --child";
    SECURITY_ATTRIBUTES sa = {sizeof(sa), &sd, FALSE};
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(executable, &command[0], &sa, nullptr, FALSE,
                        CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        std::wcout << L"CreateProcessW: ошибка " << GetLastError() << L"\n";
        CloseHandle(token);
        return 1;
    }

    // Для сопоставления начинаем с выключенной SeDebugPrivilege независимо от исходного флага токена.
    DWORD disableStatus = SetPrivilege(token, luid, 0);
    if (disableStatus != ERROR_SUCCESS && disableStatus != ERROR_NOT_ALL_ASSIGNED)
        std::wcout << L"Не удалось отключить привилегию, код " << disableStatus << L"\n";
    bool before = TryOpen(pi.dwProcessId, L"До включения");
    DWORD enableStatus = SetPrivilege(token, luid, SE_PRIVILEGE_ENABLED);
    if (enableStatus == ERROR_NOT_ALL_ASSIGNED)
        std::wcout << L"AdjustTokenPrivileges: ERROR_NOT_ALL_ASSIGNED (1300).\n";
    else if (enableStatus != ERROR_SUCCESS)
        std::wcout << L"AdjustTokenPrivileges: ошибка " << enableStatus << L"\n";
    else
        std::wcout << L"SeDebugPrivilege включена.\n";
    bool after = TryOpen(pi.dwProcessId, L"После попытки включения");
    if (!before && after && disableStatus == ERROR_SUCCESS && enableStatus == ERROR_SUCCESS)
        std::wcout << L"Результат: доступ появился после включения привилегии.\n";
    else
        std::wcout << L"Сравнение зависит от токена и политики системы; автоматического доказательства нет.\n";

    // Восстанавливаем исходные атрибуты привилегии и затем разрешаем тестовому процессу завершиться.
    if (found) {
        DWORD restoreStatus = SetPrivilege(token, luid, original);
        if (restoreStatus != ERROR_SUCCESS)
            std::wcout << L"Не удалось восстановить состояние привилегии, код " << restoreStatus << L"\n";
    }
    if (ResumeThread(pi.hThread) == static_cast<DWORD>(-1)) {
        std::wcout << L"ResumeThread: ошибка " << GetLastError() << L"\n";
        TerminateProcess(pi.hProcess, 1); // Только созданный нами тестовый процесс.
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(token);
    return 0;
}
