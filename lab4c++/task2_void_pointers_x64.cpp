#include <iostream>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    std::cout << "=== САМОСТОЯТЕЛЬНО 1: УКАЗАТЕЛИ void* И РАЗМЕРЫ В x64 ===" << std::endl;

    // Создаём два объекта разного типа: адрес каждого дальше будет храниться в универсальном void*.
    int numInt = 42;
    long numLong = 123456L;

    // void* сохраняет адрес, но сам по себе не хранит сведения о типе объекта по этому адресу.
    void* ptrVoid1 = &numInt;
    void* ptrVoid2 = &numLong;

    // Перед чтением возвращаем каждому адресу исходный тип указателя; неверный тип привёл бы к ошибке.
    int* ptrInt = static_cast<int*>(ptrVoid1);
    long* ptrLong = static_cast<long*>(ptrVoid2);

    // Разыменование читает значение объекта по адресу; печатаем и значение, и адрес для сравнения.
    std::cout << "\n[Извлеченные значения]:" << std::endl;
    std::cout << "  Значение из ptrInt:  " << *ptrInt << " (адрес: " << ptrInt << ")" << std::endl;
    std::cout << "  Значение из ptrLong: " << *ptrLong << " (адрес: " << ptrLong << ")" << std::endl;

    // sizeof измеряет выбранные типы в текущей сборке; указатели отражают разрядность адресного пространства.
    std::cout << "\n[Размеры типов и указателей в текущей системе]:" << std::endl;
    std::cout << "  Разрядность сборки:    " << (sizeof(void*) * 8) << "-бит" << std::endl;
    std::cout << "  sizeof(int):           " << sizeof(int) << " байт (" << sizeof(int) * 8 << " бит)" << std::endl;
    std::cout << "  sizeof(long):          " << sizeof(long) << " байт (" << sizeof(long) * 8 << " бит)" << std::endl;
    std::cout << "  sizeof(long long):     " << sizeof(long long) << " байт (" << sizeof(long long) * 8 << " бит)" << std::endl;
    std::cout << "  sizeof(void*):         " << sizeof(void*) << " байт (" << sizeof(void*) * 8 << " бит)" << std::endl;
    std::cout << "  sizeof(int*):          " << sizeof(int*) << " байт (" << sizeof(int*) * 8 << " бит)" << std::endl;
    std::cout << "  sizeof(long*):         " << sizeof(long*) << " байт (" << sizeof(long*) * 8 << " бит)" << std::endl;

    return 0;
}
