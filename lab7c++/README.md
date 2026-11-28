# Лабораторная работа №7: привилегии токена и DACL файла

**Подробная теория для каждой программы:** [читать на странице с разбором](explanations.html#detailed-theory) или [открыть текст theory.md](theory.md).

Две программы для Windows показывают, как включить имеющуюся привилегию в токене процесса и как прочитать список управления доступом файла. Пример с привилегией использует разрешённую условием замену `SeShutdownPrivilege` на `SeDebugPrivilege` и не перезагружает компьютер.

| Файл | Назначение |
| --- | --- |
| [programs.html](programs.html) | Обе программы, переключение «с комментариями / без комментариев», копирование и инструкции запуска |
| [explanations.html](explanations.html) | Разбор блоков кода, теория, словарь и краткая версия для повторения |
| [assignment.md](assignment.md) | Исходный текст задания |
| [task1_privilege.cpp](task1_privilege.cpp) | Опыт с `OpenProcessToken`, `LookupPrivilegeValueW`, `AdjustTokenPrivileges` и `OpenProcess` |
| [task2_dacl_audit.cpp](task2_dacl_audit.cpp) | Чтение DACL и вывод типа ACE и SID |
| `task1_privilege_clean.cpp`, `task2_dacl_audit_clean.cpp` | Те же программы без комментариев |

## Задание 1. Привилегия в токене

Программа создаёт собственный приостановленный тестовый процесс с пустым DACL, отключает `SeDebugPrivilege` в своём токене и пытается получить `PROCESS_QUERY_INFORMATION` через `OpenProcess`. Затем она пытается включить привилегию и повторяет запрос. В конце она восстанавливает первоначальное состояние привилегии, запускает тестовый процесс до завершения и закрывает дескрипторы. Отказ `OpenProcess` обычно имеет код 5 (`ERROR_ACCESS_DENIED`): в этом опыте проверяется доступ к процессу, а не выполнение выключения.

Если привилегия присутствует в токене, при подходящей политике системы второй вызов может получить доступ. Если её нет, `AdjustTokenPrivileges` возвращает признак `ERROR_NOT_ALL_ASSIGNED` (1300), даже когда сама функция вернула ненулевое значение. Эта функция не добавляет отсутствующую привилегию. Для опыта с включением обычно нужен терминал с повышенными правами администратора; наличие привилегии зависит от токена и политики системы. Запуск без повышения тоже полезен: он показывает отсутствие привилегии и отсутствие доступа.

Это безопасная альтернатива из условия: здесь используется `SeDebugPrivilege`, а не проверка `SeShutdownPrivilege` и не вызов реальной перезагрузки. Поэтому программа не демонстрирует код `ERROR_PRIVILEGE_NOT_HELD` именно при выключении.

## Задание 2. Аудит DACL

Программа принимает путь как аргумент. Без аргумента она сама создаёт уникальный временный файл, исследует его DACL и удаляет файл при выходе. Она вызывает `GetNamedSecurityInfoW`, затем `GetAclInformation` и перебирает ACE с `GetAce`. Для разрешающих и запрещающих обычных, callback и object ACE она выводит тип и SID; неизвестные типы помечает отдельно. Дескриптор безопасности и строки SID освобождаются через `LocalFree`. Запись показывается в исходном порядке DACL.

`NULL` DACL и пустой DACL — разные ситуации: первый не ограничивает доступ проверкой DACL, второй не содержит разрешающих записей. Список ACE сам по себе не является итоговой проверкой эффективного доступа конкретного пользователя: важны токен, маски прав и другие правила системы.

## Сборка и запуск

Нужны Windows и MSVC с Windows SDK либо MinGW-w64. В **Developer Command Prompt for Visual Studio** перейдите в папку `lab7c++` и выполните:

```bat
cl /EHsc /utf-8 task1_privilege.cpp /Fe:task1.exe advapi32.lib
cl /EHsc /utf-8 task2_dacl_audit.cpp /Fe:task2.exe advapi32.lib
task1.exe
task2.exe "C:\путь к файлу\example.txt"
```

Можно запустить `task2.exe` без аргумента: он сам подготовит временный файл. Путь к собственному файлу передаётся аргументом. Для файла необходимо право читать его дескриптор безопасности. Ошибка 2 означает, что файл не найден; ошибка 5 — доступ запрещён.

MinGW-w64:

```bat
g++ -std=c++17 -municode task1_privilege.cpp -o task1.exe -ladvapi32
g++ -std=c++17 -municode task2_dacl_audit.cpp -o task2.exe -ladvapi32
```

## Что проверено

Обе программы собраны MSVC x64 с `/W4`. В ограниченном токене первый опыт вывел код 1300 и два отказа с кодом 5; успешное включение привилегии в повышенном токене здесь не проверено. Вторая программа вывела ACE реального файла и корректно обработала отсутствующий путь. Значения SID и конкретные результаты зависят от файла и окружения.

## Источники

- [AdjustTokenPrivileges — Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-adjusttokenprivileges)
- [Права доступа к процессу — Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/procthread/process-security-and-access-rights)
- [GetNamedSecurityInfoW — Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getnamedsecurityinfow)
- [NULL DACL и пустой DACL — Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/secauthz/null-dacls-and-empty-dacls)
