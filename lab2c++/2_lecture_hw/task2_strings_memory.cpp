#include <iostream>

int main() {
    // str — массив из символов вместе с завершающим нулём '\0'.
    char str[] = "Hello";
    // p — указатель, который хранит адрес строкового литерала.
    const char* p = "Hello";

    // sizeof массива показывает размер всего массива, а sizeof указателя —
    // размер адреса. Это разные объекты, хотя оба связаны со строкой Hello.
    std::cout << sizeof(str) << " " << sizeof(p) << std::endl;

    return 0;
}
