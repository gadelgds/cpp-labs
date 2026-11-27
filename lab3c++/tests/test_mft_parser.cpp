// Проверка разборщика MFT на искусственной записи; настоящий том не открывается.
#define wmain mft_program_main
#include "../task2_mft_resident_theory.cpp"
#undef wmain
#include <cassert>

template<class T> void Put(std::vector<BYTE>& buffer, size_t pos, T value) {
    std::memcpy(buffer.data() + pos, &value, sizeof(value));
}

int main() {
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stderr), _O_U16TEXT);
    std::vector<BYTE> record(1024, 0);
    std::memcpy(record.data(), "FILE", 4);
    Put<WORD>(record, 16, 3);        // sequence
    Put<WORD>(record, 20, 56);       // начало атрибутов
    Put<WORD>(record, 22, 1);        // флаги
    Put<DWORD>(record, 24, 156);     // использовано байтов
    Put<DWORD>(record, 56, 0x30);    // резидентный $FILE_NAME
    Put<DWORD>(record, 60, 32);
    Put<WORD>(record, 70, 2);
    Put<DWORD>(record, 72, 4);
    Put<WORD>(record, 76, 24);
    Put<DWORD>(record, 88, 0x80);    // нерезидентный $DATA
    Put<DWORD>(record, 92, 64);
    record[96] = 1;
    Put<WORD>(record, 102, 3);
    Put<ULONGLONG>(record, 136, 2049024);
    Put<DWORD>(record, 152, 0xffffffff);
    assert(PrintRecord(record.data(), record.size()));

    Put<DWORD>(record, 92, 1024);    // Длина не может выходить за запись.
    assert(!PrintRecord(record.data(), record.size()));
    assert(!PrintRecord(record.data(), 20));
    return 0;
}
