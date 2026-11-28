# Лабораторная работа №8: Потоки, CRT и контекст процессора

**Подробная теория для каждой программы:** [читать на странице с разбором](explanations.html#detailed-theory) или [открыть текст theory.md](theory.md).

[Условие](assignment.md) · [Программы](programs.html) · [Разбор и теория](explanations.html)

## 1. CreateThread и _beginthreadex

Файл: [task1_createthread_vs_beginthreadex.cpp](task1_createthread_vs_beginthreadex.cpp). Соберите с psapi.lib. Запустите task1.exe create и task1.exe begin по отдельности.

Оба варианта создают по 10 000 потоков последовательно. Для каждого API используется функция с правильной сигнатурой. Печатаются измеренные WorkingSet и PrivateUsage; заранее заданного вывода о росте памяти нет.

## 2. Контекст приостановленного потока

Файл: [task2_suspended_hook.cpp](task2_suspended_hook.cpp). Соберите x86 или x64 и запустите. Программа вычисляет Fib(40); скорость зависит от сборки.

Создаётся поток CREATE_SUSPENDED. Программа получает контекст, подготавливает стек в соответствии с ABI x86/x64, меняет EIP/RIP и вызывает ResumeThread. HookThread завершает поток через ExitThread; результат проверяется по флагам и вычисленному значению. Это низкоуровневый учебный эксперимент, чувствительный к ОС и защитам.

## Теория

CreateThread — API Windows, а _beginthreadex выполняет дополнительные действия CRT. Microsoft рекомендует использовать _beginthreadex, когда поток работает с CRT. Реальный расход памяти зависит от версии библиотеки, аллокатора и условий. Нельзя гарантировать утечку в каждом запуске или доказать её одним показателем PrivateUsage. Контекст потока содержит регистры. Перенаправление EIP/RIP без корректного стека и точки завершения может привести к сбою. Такая подмена — учебная демонстрация, а не переносимая техника для обычных приложений.

## Сборка

Каждый файл собирается отдельно. Команды MSVC и MinGW-w64 приведены рядом с программами в [programs.html](programs.html).

Показания памяти зависят от CRT и ОС. Два показателя не доказывают утечку; результат каждого запуска необходимо измерить.

## Источники

- [Потоки и CRT](https://learn.microsoft.com/en-us/cpp/parallel/multithreading-with-c-and-win32) — Microsoft Learn
- [Соглашение вызовов x64](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention) — Microsoft Learn

Исходная подробная версия до исправлений сохранена: [explanations_original.html](explanations_original.html). Примеры кода в ней могут быть устаревшими; актуальные объяснения — в `explanations.html` и `theory.md`.
