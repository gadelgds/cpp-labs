#include <iostream>
#include <cstdio>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    std::cout << "Введите строку текста и нажмите [Enter]: ";

    // getchar возвращает int, чтобы можно было представить все значения char
    // и отдельное служебное значение EOF.
    int ch;
    int spaceCount = 0;

    // Читаем строку посимвольно. Цикл останавливается на Enter ('\n') либо
    // если поток закончился (EOF); завершающий перенос строки не учитывается.
    while ((ch = getchar()) != '\n' && ch != EOF) {
        if (ch == ' ') {
            // Увеличиваем счётчик только для обычного пробела.
            spaceCount++;
        }
    }

    std::cout << "Количество введенных пробелов: " << spaceCount << std::endl;

    return 0;
}
