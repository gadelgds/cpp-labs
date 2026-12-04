#include <iostream>
#include <iomanip>

int main() {
    #if defined(_WIN32)
    system("chcp 65001 > nul");
    #endif

    // Исходные данные примера: цена и сумма, которую передал покупатель.
    int price = 350;
    int money = 500;
    // Сдача находится обычным вычитанием целых рублей.
    int change = money - price;

    // Дробь 0.15 соответствует скидке 15%; цену умножаем на оставшиеся 85%.
    double discount = 0.15;
    double discountedPrice = price * (1.0 - discount);

    std::cout << "Цена товара:          " << price << " руб." << std::endl;
    std::cout << "Купюра покупателя:    " << money << " руб." << std::endl;
    std::cout << "Сдача:                " << change << " руб." << std::endl;

    // Для денежных значений показываем ровно два знака после точки.
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Скидка:               " << (discount * 100.0) << "%" << std::endl;
    std::cout << "Цена со скидкой:      " << discountedPrice << " руб." << std::endl;

    return 0;
}
