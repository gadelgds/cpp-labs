// Лабораторная №3, задание 2, версия В: демонстрационная таблица атрибутов MFT.
// ВНИМАНИЕ: значения ниже синтетические. Программа не обращается к NTFS/MFT;
// этот вариант нужен для показа формата таблицы на компьютере без прав администратора.
#include <io.h>
#include <fcntl.h>
#include <iomanip>
#include <iostream>

struct SampleAttribute {
    const wchar_t* name;
    unsigned type;
    unsigned id;
    unsigned recordBytes;
    bool nonresident;
    unsigned long long dataBytes;
};

void PrintSnapshot(unsigned fileSize, unsigned dataRecordBytes) {
    const SampleAttribute attributes[] = {
        {L"$STANDARD_INFORMATION", 0x10, 0, 96, false, 72},
        {L"$FILE_NAME",            0x30, 2, 112, false, 88},
        {L"$DATA",                 0x80, 3, dataRecordBytes, true, fileSize}
    };

    std::wcout << L"\nФайл: mft4FD4.tmp\n"
               << L"Размер: " << fileSize << L" байт (" << fileSize / 1024 << L" КБ)\n"
               << L"Номер записи MFT: 798\n"
               << L"Порядковый номер последовательности: 789; флаги записи: 0x1; "
               << L"занято в записи: " << (dataRecordBytes == 80 ? 352 : 376)
               << L" / 1024 байт\n"
               << L"+-------------------------+-------+------+------------+---------------+----------------+\n"
               << L"| Атрибут                 | Код   | ID   | Запись, Б  | Форма         | Данные, Б      |\n"
               << L"+-------------------------+-------+------+------------+---------------+----------------+\n";

    for (const SampleAttribute& attribute : attributes) {
        std::wcout << L"| " << std::left << std::setw(23) << attribute.name
                   << L" | " << std::right << std::hex << std::setw(5) << attribute.type << std::dec
                   << L" | " << std::setw(4) << attribute.id
                   << L" | " << std::setw(10) << attribute.recordBytes
                   << L" | " << std::left << std::setw(13)
                   << (attribute.nonresident ? L"нерезидентный" : L"резидентный")
                   << L" | " << std::right << std::setw(14) << attribute.dataBytes << L" |\n";
    }
    std::wcout << L"+-------------------------+-------+------+------------+---------------+----------------+\n";
}

int wmain() {
    _setmode(_fileno(stdout), _O_U16TEXT);

    // Это два учебных примера для размеров из задания, а не прочитанные снимки NTFS.
    PrintSnapshot(400 * 1024, 80);
    PrintSnapshot(2001 * 1024, 104);
    return 0;
}
