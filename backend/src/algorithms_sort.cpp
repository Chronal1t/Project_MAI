#include "algorithms_bridge.h"
#include <memory>
// В модуле команды своя структура Task. Переименовываем её только здесь.
#define Task SortTask
#include "algorithms/sort/Sort.cpp"
#undef Task

using namespace std;

std::string lowerName(std::string text);
static std::string normalizeName(const std::string& name) {
    auto s = lowerName(name);
    size_t first = s.find_first_not_of(' ');
    return first == std::string::npos ? "" : s.substr(first, s.find_last_not_of(' ') - first + 1);
}
static std::string paddedId(int id) {
    std::string s = std::to_string(id);
    return std::string(10 - s.size(), '0') + s;
}
// Шестнадцатеричные ключи сохраняют порядок байтов и не выходят за ограничители MergeSort.
static std::string encoded(const std::string& s) {
    const char hex[] = "0123456789ABCDEF";
    std::string result = "0";
    for (unsigned char c : s) {
        result += hex[c / 16];
        result += hex[c % 16];
    }
    return result;
}
void sortTaskArray(Task* arr, int count, const std::string& field, const std::string& algorithm,
                   bool ascending) {
    std::unique_ptr<SortTask[]> keys(new SortTask[count]{});
    std::unique_ptr<Task[]> original(new Task[count]);
    for (int i = 0; i < count; ++i) {
        original[i] = arr[i];
        keys[i].id = i;
        std::string key;
        if (field == "name") {
            key = arr[i].name;
        } else if (field == "normalized") {
            key = normalizeName(arr[i].name);
        } else if (field == "priority") {
            key = std::to_string(ascending ? arr[i].priority : 6 - arr[i].priority) +
                  arr[i].deadline.value_or("9999-12-32") + paddedId(arr[i].id);
        } else if (field == "deadline") {
            if (!arr[i].deadline) {
                key = "1";
            } else {
                key = "0" + *arr[i].deadline;
                if (!ascending) {
                    for (size_t j = 1; j < key.size(); ++j) {
                        if (key[j] >= '0' && key[j] <= '9') {
                            key[j] = static_cast<char>('9' - (key[j] - '0'));
                        }
                    }
                }
            }
        } else if (field == "top") {
            key = std::to_string(arr[i].priority) + arr[i].deadline.value_or("9999-12-32") +
                  paddedId(arr[i].id);
        } else {
            key = paddedId(arr[i].id);
        }
        keys[i].name = encoded(key);
        keys[i].deadline = encoded(key);
        keys[i].priority = arr[i].priority;
    }
    std::string criterion = "name";
    if (field == "priority" || field == "deadline") {
        ascending = true;
    }
    if (algorithm == "merge") {
        MergeSort(keys.get(), criterion, count, ascending);
    } else if (algorithm == "insertion") {
        InsertionSort(keys.get(), criterion, count, ascending);
    } else {
        QuickSort(keys.get(), criterion, count, ascending);
    }
    for (int i = 0; i < count; ++i) {
        arr[i] = original[keys[i].id];
    }
}
