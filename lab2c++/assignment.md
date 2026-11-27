# Условие лабораторной работы №2

Источник: `2 10.03 Лаб_Cpp__L2___stud_cut.docx`. Ниже приведён текст документа, включая примеры преподавателя.

Дополнительные задания с фотографий представлены в папках [2_lecture_hw](2_lecture_hw/) и [3_practice_hw](3_practice_hw/).

Лабораторная работа №2

1. Расшифровать префиксы и определить реальный тип данных для переменных:

LPCSTR pszName, LPVOID lpBuffer, HMODULE hMod, DWORD cbSize

2. Написать программу, которая выводит через sizeof() размеры базовых типов C++ (int, long, long long, void*) и типов Win32 (DWORD, LONG, ULONG_PTR, DWORD_ptr, INT_PTR). Скомпилировать программу в конфигурациях x86 и x64. Записать результаты в таблицу и объяснить разницу в поведении типов.

Например:

```cpp
#include <windows.h>
#include <iostream>
int main() {
    setlocale(LC_ALL, "Russian");
    std::cout << "=== Исследование моделей данных ===" << std::endl;
    std::cout << "Размер int: "          << sizeof(int) << " байт" << std::endl;
    return 0;
}
```

3. Скомпилировать в x86 и x64. При обнаружении ошибки исправить.

```cpp
#include <windows.h>
#include <iostream>
void ProcessData(DWORD dataStylePointer) {
    int* pNumber = (int*)dataStylePointer;
    if (pNumber != nullptr) {
        std::cout << "Value: " << *pNumber << std::endl;
    }
}
int main() {
    int criticalValue = 2026;
    int* lpContext = &criticalValue;
    // ЗАДАНИЕ: Скомпилировать в x86 и в x64. При обнаружении ошибки/предупреждения — исправить.
    DWORD TRUNCATED_PTR = (DWORD)lpContext;
    ProcessData(TRUNCATED_PTR);
    return 0;
}
```

4. Написать программу, которая открывает три разных ядра Windows: например, создает/открывает файл (CreateFile), создает событие (CreateEvent) и получает хэндл текущего процесса (GetCurrentProcess). Вывести их численные значения на экран (приведя к void* или UINT_PTR).Почему значения хэндлов часто кратны 4 и похожи на малые числа, а GetCurrentProcess возвращает псевдо-хэндл -1 (0xFFFFFFFF)?
