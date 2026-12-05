#include <windows.h>
#include <iostream>
#include <string>

// Считывает STUDENT_ID из окружения этого процесса и готовит строку UTF-8 для консоли.
bool ReadStudentId(std::string& result) {
    wchar_t buffer[256] = {};
    DWORD len = GetEnvironmentVariableW(L"STUDENT_ID", buffer, 256);
    if (len == 0 || len >= 256) return false;

    char valueUtf8[1024] = {};
    if (!WideCharToMultiByte(CP_UTF8, 0, buffer, -1, valueUtf8,
                             sizeof(valueUtf8), nullptr, nullptr)) {
        return false;
    }
    result = valueUtf8;
    return true;
}

int wmain(int argc, wchar_t* argv[]) {
    system("chcp 65001 > nul");
    // Parent передаёт два дескриптора: свой процесс и событие, которым Child подтвердит первое чтение.
    if (argc != 3) {
        std::cout << "Запустите Child.exe через Parent.exe." << std::endl;
        return 1;
    }
    // Проверяем первое число и преобразуем его в настоящий HANDLE процесса Parent.
    wchar_t* parentEnd = nullptr;
    unsigned long long parentNumber = wcstoull(argv[1], &parentEnd, 10);
    if (!parentEnd || *parentEnd || !parentNumber ||
        static_cast<UINT_PTR>(parentNumber) != parentNumber) return 1;
    HANDLE parent = reinterpret_cast<HANDLE>(static_cast<UINT_PTR>(parentNumber));

    // Второй аргумент — унаследованный HANDLE события готовности.
    wchar_t* eventEnd = nullptr;
    unsigned long long eventNumber = wcstoull(argv[2], &eventEnd, 10);
    if (!eventEnd || *eventEnd || !eventNumber ||
        static_cast<UINT_PTR>(eventNumber) != eventNumber) {
        CloseHandle(parent);
        return 1;
    }
    HANDLE readReady = reinterpret_cast<HANDLE>(static_cast<UINT_PTR>(eventNumber));

    // Читаем и сохраняем копию окружения Child до того, как Parent получит разрешение менять своё значение.
    std::string valueBefore;
    if (!ReadStudentId(valueBefore)) {
        std::cout << "Не удалось прочитать STUDENT_ID до изменения в Parent." << std::endl;
        CloseHandle(parent);
        CloseHandle(readReady);
        return 1;
    }

    // Сигнал сообщит Parent, что первое значение уже считано; после этого Parent может изменить своё окружение.
    if (!SetEvent(readReady)) {
        std::cout << "Ошибка SetEvent: " << GetLastError() << std::endl;
        CloseHandle(parent);
        CloseHandle(readReady);
        return 1;
    }
    CloseHandle(readReady);

    // Теперь ожидаем полного завершения Parent, а затем проверим окружение Child повторно.
    DWORD waitResult = WaitForSingleObject(parent, INFINITE);
    CloseHandle(parent);
    if (waitResult != WAIT_OBJECT_0) {
        std::cout << "Не удалось дождаться родителя." << std::endl;
        return 1;
    }
    // Повторно читаем ту же переменную после завершения Parent — это вторая точка сравнения.
    std::string valueAfter;
    if (!ReadStudentId(valueAfter)) {
        std::cout << "Не удалось повторно прочитать STUDENT_ID." << std::endl;
        return 1;
    }

    // Печатаем обе сохранённые величины рядом, чтобы явно показать, что значение Child не изменилось.
    std::cout << "Child: STUDENT_ID до изменения в Parent    = " << valueBefore << std::endl;
    std::cout << "Child: STUDENT_ID после завершения Parent = " << valueAfter << std::endl;
    std::cout << "Parent менял своё значение на 99999; окружение Child осталось отдельной копией." << std::endl;
    system("pause");
    return 0;
}
