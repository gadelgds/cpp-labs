#include <windows.h>
#include <iostream>

// Исправлено: замена DWORD на DWORD_PTR для предотвращения усечения адреса в x64
void ProcessData(DWORD_PTR dataStylePointer) {
    // DWORD_PTR способен вместить указатель и в x86, и в x64.
    // reinterpret_cast восстанавливает адрес исходной переменной.
    int* pNumber = reinterpret_cast<int*>(dataStylePointer);
    if (pNumber != nullptr) {
        // Разыменование читает значение int по адресу, а не само число-адрес.
        std::cout << "Value: " << *pNumber << std::endl;
    }
}

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    // Создаём значение и указатель на него; время жизни переменной
    // продолжается до конца main, поэтому адрес действителен при вызове.
    int criticalValue = 2026;
    int* lpContext = &criticalValue;

    // Исправлено: каст указателя в 64-битный тип DWORD_PTR вместо 32-битного DWORD
    DWORD_PTR SAFE_PTR = (DWORD_PTR)lpContext;

    // Передаём адрес через целочисленный тип, не теряющий старшие биты x64.
    ProcessData(SAFE_PTR);

    return 0;
}
