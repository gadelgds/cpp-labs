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
    // Это событие Child подаст после первого чтения; Parent не меняет STUDENT_ID раньше этого сигнала.
    SECURITY_ATTRIBUTES eventAttributes = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE childReadReady = CreateEventW(&eventAttributes, TRUE, FALSE, nullptr);
    if (!childReadReady) {
        std::cout << "Ошибка CreateEventW: " << GetLastError() << std::endl;
        CloseHandle(selfForChild);
        return 1;
    }
    // Получаем путь именно к Parent.exe и собираем путь к Child.exe в той же папке.
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(nullptr, path, 32768);
    if (!n || n >= 32768) {
        CloseHandle(childReadReady);
        CloseHandle(selfForChild);
        return 1;
    }
    std::wstring childPath(path);
    size_t slash = childPath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        CloseHandle(childReadReady);
        CloseHandle(selfForChild);
        return 1;
    }
    childPath = childPath.substr(0, slash + 1) + L"Child.exe";
    // Кавычки защищают путь с пробелами; потомку передаются дескрипторы Parent и события готовности.
    std::wstring command = L"\"" + childPath + L"\" " +
                           std::to_wstring(static_cast<unsigned long long>(reinterpret_cast<UINT_PTR>(selfForChild))) + L" " +
                           std::to_wstring(static_cast<unsigned long long>(reinterpret_cast<UINT_PTR>(childReadReady)));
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
        CloseHandle(childReadReady);
        return 1;
    }
    std::cout << "Parent: создан Child.exe, PID=" << pi.dwProcessId << std::endl;
    // Событие доказывает, что Child уже прочитал исходное значение из своей копии окружения.
    HANDLE readyOrExit[] = {childReadReady, pi.hProcess};
    DWORD childReadyResult = WaitForMultipleObjects(2, readyOrExit, FALSE, INFINITE);
    DWORD childReadyError = childReadyResult == WAIT_FAILED ? GetLastError() : ERROR_SUCCESS;
    CloseHandle(childReadReady);
    if (childReadyResult != WAIT_OBJECT_0) {
        if (childReadyResult == WAIT_OBJECT_0 + 1)
            std::cout << "Child завершился, не подтвердив первое чтение." << std::endl;
        else {
            std::cout << "Ошибка ожидания первого чтения Child: " << childReadyError << std::endl;
            TerminateProcess(pi.hProcess, 1);
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 1;
    }
    std::cout << "Parent: Child сохранил исходное значение STUDENT_ID." << std::endl;
    // Только после первого чтения Child меняем собственную копию окружения Parent.
    bool changed = SetEnvironmentVariableW(L"STUDENT_ID", L"99999") != FALSE;
    if (changed) std::cout << "Parent: STUDENT_ID изменён на 99999, завершаюсь." << std::endl;
    else std::cout << "Ошибка изменения переменной: " << GetLastError() << std::endl;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return changed ? 0 : 1;
}
