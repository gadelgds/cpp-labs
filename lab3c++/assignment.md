# Условие лабораторной работы №3

Источник: `3 lab__10 10 26-1.docx`. Ниже приведён текст документа, включая примеры преподавателя.

**Уточнение к пункту 2:** в сравнении имеется в виду больше 2000 КБ, а не 2000 байт; требуется вывести запись этого файла в MFT таблицей.

10.10.2026

1. Написать консольное приложение на C++, копирующее файл большого объема (от 1 ГБ) блоками фиксированного размера (например, 64 КБ) с использованием FILE_FLAG_OVERLAPPED и событий (hEvent).

2. Умение читать MTF файл при условии, что на диске размер одного и того же файла в одном случае строго меньше 500 КБ, в другом больше 2000.

3. Написать небольшую утилиту, которая создает два файла с разным объемом текстовых данных, а затем опрашивает файловую систему о том, сколько реальных физических байт эти файлы заняли на жестком диске вне таблицы MFT.

Кейс 1 (Маленький файл): Размер содержимого — строго 200 байт.

Кейс 2 (Большой файл): Размер содержимого — строго 2000 байт (чуть меньше 2 КБ).

```cpp
#include <windows.h>
#include <iostream>
void investigateFile(const wchar_t* fileName, DWORD bytesToWrite) {
    HANDLE hFile = CreateFileW(fileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        std::wcout << L"Ошибка создания файла: " << GetLastError() << std::endl;
        return;
    }
    char* buffer = new char[bytesToWrite];
    memset(buffer, 'A', bytesToWrite);
    DWORD bytesWritten = 0;
    WriteFile(hFile, buffer, bytesToWrite, &bytesWritten, NULL);
    CloseHandle(hFile);
    delete[] buffer;
    DWORD highSize = 0;
    DWORD physicalSize = GetCompressedFileSizeW(fileName, &highSize);
    std::wcout << L"Файл: " << fileName << std::endl;
    std::wcout << L"  Записано данных (логический размер): " << bytesToWrite << L" байт." << std::endl;
    std::wcout << L"  Занято на диске (физический размер): " << physicalSize << L" байт." << std::endl;
    std::wcout << L"--------------------------------------------------" << std::endl;
}
int main() {
    setlocale(LC_ALL, "Russian");
    investigateFile(L"small_file.txt", 200);   // Кейс 1
    investigateFile(L"large_file.txt", 2000); // Кейс 2
    return 0;
}
```

4. Исследование эффекта блокировки потока при синхронном вводе-выводе

Написать простую консольную программу, которая пытается делать два дела одновременно:

Имитировать работу интерфейса: непрерывно выводить в консоль бегущие точки или счетчик времени в цикле.

По команде пользователя начать читать тяжелый файл с диска (например, ISO-образ или фильм на 2–4 ГБ).

```cpp
#include <windows.h>
#include <iostream>
int main() {
    setlocale(LC_ALL, "Russian");
    std::wcout << L"=== ТЕСТ СИНХРОННОЙ БЛОКИРОВКИ ===" << std::endl;
    std::wcout << L"Для начала эксперимента нажмите Enter..." << std::endl;
    std::cin.get();
    HANDLE hFile = CreateFileW(L"C:\\large_test_file.iso", GENERIC_READ, FILE_SHARE_READ,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        std::wcout << L"Ошибка открытия файла! Проверьте путь. Код: " << GetLastError() << std::endl;
        return 1;
    }
        DWORD bufferSize = 10 * 1024 * 1024;
    char* buffer = new char[bufferSize];
    DWORD bytesRead = 0;
    std::wcout << L"Начинаем процесс... Каждую секунду программа должна выводить точку." << std::endl;
    std::wcout << L"Но сейчас мы вызовем тяжелое синхронное чтение диска..." << std::endl;
    Sleep(2000);
    for (int i = 1; i <= 10; i++) {
        std::wcout << L"Точка " << i << L" (Поток работает...)" << std::endl;
        Sleep(500); // Имитация работы интерфейса
if (i == 5) {
            std::wcout << L"\n!!! ВНИМАНИЕ: Вызываем ReadFile(). Поток уходит в состояние Waiting..." << std::endl;
            // Тяжелый системный вызов. Поток ЗАМЕРАЕТ здесь, пока диск не отдаст данные.
            ReadFile(hFile, buffer, bufferSize, &bytesRead, NULL);
            std::wcout << L"!!! ReadFile() завершился! Данные получены, поток проснулся.\n" << std::endl;
        }
    }
    std::wcout << L"Эксперимент окончен." << std::endl;
    CloseHandle(hFile);
    delete[] buffer;
    return 0;
}
```
