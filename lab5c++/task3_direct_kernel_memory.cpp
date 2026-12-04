#include <windows.h>
#include <iostream>
#include <limits>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    std::cout << "=== ПРАКТИКА №3: ВЫДЕЛЕНИЕ ПАМЯТИ НАПРЯМУЮ У ЯДРА WINDOWS (VirtualAlloc) ===" << std::endl;

    // 1. Просим количество элементов; при неверном вводе или нуле используем безопасное значение по умолчанию.
    size_t count = 10000;
    std::cout << "Введите размер массива целых чисел (по умолчанию 10000): ";
    if (!(std::cin >> count) || count == 0) {
        count = 10000;
    }

    // Ограничиваем индекс так, чтобы i*i помещалось в int, а умножение на sizeof(int) не переполняло size_t.
    if (count > 46341 || count > (std::numeric_limits<size_t>::max)() / sizeof(int)) {
        std::cout << "Слишком большой размер; допустимо не более 46341 элемента." << std::endl;
        return 1;
    }

    size_t sizeInBytes = count * sizeof(int);
    std::cout << "Запрошено элементов: " << count
              << " (" << sizeInBytes << " байт / ~" << (sizeInBytes / 1024) << " КБ)" << std::endl;

    // 2. MEM_RESERVE резервирует диапазон адресов, MEM_COMMIT делает страницы доступными для чтения и записи.
    int* pArray = static_cast<int*>(VirtualAlloc(
        NULL,                   // Ядро само выбирает базовый адрес в адресном пространстве
        sizeInBytes,            // Объем выделяемой памяти в байтах
        MEM_COMMIT | MEM_RESERVE, // Резервирование адресов и обязательства по памяти
        PAGE_READWRITE          // Права доступа: чтение и запись
    ));

    if (pArray == NULL) {
        std::cout << "Ошибка выделения памяти у ядра: " << GetLastError() << std::endl;
        return 1;
    }

    std::cout << "Память успешно выделена ядром по адресу: " << static_cast<void*>(pArray) << std::endl;

    // 3. Записываем значение в каждый элемент уже выделенного диапазона; начальный индекс даёт квадрат ноль.
    for (size_t i = 0; i < count; ++i) {
        pArray[i] = static_cast<int>(i * i);
    }

    // 4. Показываем не весь массив, а максимум 10 значений, чтобы объём вывода не зависел от count.
    std::cout << "\nПервые 10 элементов массива (квадраты индексов):" << std::endl;
    for (size_t i = 0; i < 10 && i < count; ++i) {
        std::cout << "  pArray[" << i << "] = " << pArray[i] << std::endl;
    }

    // 5. MEM_RELEASE освобождает весь зарезервированный диапазон; для этого режима размер обязан быть нулём.
    BOOL freeSuccess = VirtualFree(
        pArray,         // Базовый адрес освобождаемого блока
        0,              // Для MEM_RELEASE размер обязан быть равен 0
        MEM_RELEASE     // Освобождение обязательств и виртуального диапазона
    );

    if (freeSuccess) {
        std::cout << "\nПамять успешно возвращена ядру Windows (VirtualFree MEM_RELEASE)." << std::endl;
    } else {
        std::cout << "\nОшибка освобождения памяти: " << GetLastError() << std::endl;
    }

    return 0;
}
