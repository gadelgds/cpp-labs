#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <cstdio>
#include <cstring>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    // Массив должен вмещать исходный текст, десятичную запись числа и завершающий нулевой байт C-строки.
    char clientStr[128] = "Клиент №";
    int ID = 245;

    // Временный буфер принимает результат преобразования int в символы.
    char idStr[32];

    // sprintf записывает цифры и завершающий '\0'; размер idStr выбран с запасом для int.
    sprintf(idStr, "%d", ID);

    // strcat находит конец clientStr и дописывает туда idStr вместе с новым завершающим '\0'.
    strcat(clientStr, idStr);

    // Выводим полученную строку: "Клиент №245"
    std::cout << clientStr << std::endl;

    return 0;
}
