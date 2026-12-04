#include <windows.h>
#include <iostream>
#include <string>

int main() {
    system("chcp 65001 > nul");
    // Переменная задаётся до запуска потомка: CreateProcess передаст ему снимок окружения родителя.
    if (!SetEnvironmentVariableW(L"STUDENT_ID", L"19045")) {
        std::cout << "Ошибка SetEnvironmentVariableW: " << GetLastError() << std::endl;
        return 1;
    }
    // Потомок будет ждать этот дублированный дескриптор процесса; TRUE разрешает наследование при CreateProcess.
    HANDLE selfForChild = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(),
                         &selfForChild, SYNCHRONIZE, TRUE, 0)) {
        std::cout << "Ошибка DuplicateHandle: " << GetLastError() << std::endl;
        return 1;
    }
    // Получаем путь именно к Parent.exe и собираем путь к Child.exe в той же папке.
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(nullptr, path, 32768);
    if (!n || n >= 32768) { CloseHandle(selfForChild); return 1; }
    std::wstring childPath(path);
    size_t slash = childPath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) { CloseHandle(selfForChild); return 1; }
    childPath = childPath.substr(0, slash + 1) + L"Child.exe";
    // Кавычки защищают путь с пробелами, а число передаёт потомку унаследованный дескриптор.
    std::wstring command = L"\"" + childPath + L"\" " +
                           std::to_wstring(reinterpret_cast<UINT_PTR>(selfForChild));
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    // lpEnvironment=nullptr наследует текущее окружение; bInheritHandles=TRUE передаёт выбранный HANDLE.
    BOOL ok = CreateProcessW(childPath.c_str(), &command[0], nullptr, nullptr, TRUE, 0,
                             nullptr, nullptr, &si, &pi);
    DWORD createError = ok ? ERROR_SUCCESS : GetLastError();
    CloseHandle(selfForChild);
    if (!ok) {
        std::cout << "Ошибка CreateProcessW: " << createError << std::endl;
        return 1;
    }
    std::cout << "Parent: создан Child.exe, PID=" << pi.dwProcessId << std::endl;
    // После запуска меняется только окружение родителя: уже созданный потомок продолжает видеть прежнюю копию.
    bool changed = SetEnvironmentVariableW(L"STUDENT_ID", L"99999") != FALSE;
    if (changed) std::cout << "Parent: STUDENT_ID изменён на 99999, завершаюсь." << std::endl;
    else std::cout << "Ошибка изменения переменной: " << GetLastError() << std::endl;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return changed ? 0 : 1;
}
