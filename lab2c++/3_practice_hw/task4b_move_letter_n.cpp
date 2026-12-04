#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <cstdio>
#include <cstring>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    // Исходный массив остаётся неизменным: все операции ниже собирают новую строку result.
    const char clientStr[] = "Клиент";
    int ID = 245;

    // Сначала преобразуем число в отдельную C-строку, чтобы присоединить его после перестановки букв.
    char idStr[32];
    sprintf(idStr, "%d", ID);

    // В UTF-8 кириллическая «н» занимает два байта; strstr и strlen работают с байтами.
    const char letterN[] = "н";

    // Буфера достаточно для исходного слова, перенесённой буквы, цифр и завершающего нулевого байта.
    char result[128] = "";

    // Сначала добавляем искомую букву в начало новой строки.
    strcat(result, letterN);

    // strstr возвращает адрес первого совпадения; если буквы нет, остаётся исходное содержимое result.
    const char* posN = strstr(clientStr, letterN);
    if (posN != nullptr) {
        // Разность указателей даёт число байтов перед найденной буквой, а не число Unicode-символов.
        int before = (int)(posN - clientStr);

        // Копируем часть перед «н», поэтому в исходной позиции буква повторно не появится.
        strncat(result, clientStr, before);

        // posN сдвигается на длину UTF-8-последовательности «н», и дописывается оставшаяся часть слова.
        strcat(result, posN + strlen(letterN));
    }

    // Число добавляется в конце уже переставленного слова.
    strcat(result, idStr);

    std::cout << "Исходная строка (не изменена): " << clientStr << std::endl;
    std::cout << "Результат:                     " << result << std::endl;

    return 0;
}
