#include "algorithms_bridge.h"
#include <memory>
#include <random>
// В модуле команды своя структура Task. Переименовываем её только здесь.
#define Task SearchTask
#include "algorithms/search/Search.cpp"
#include "algorithms/search/BST.cpp"
#undef Task

using namespace std;

std::string lowerName(std::string text);
static SearchTask convert(const Task& t) {
    return {t.id,
            Search::normalize(lowerName(t.name)),
            t.priority,
            t.deadline.value_or("9999-12-32"),
            t.status,
            t.teamId.value_or(0),
            t.ownerId.value_or(0),
            0};
}

// Индекс подстрок длины запроса; бинарный и линейный поиск дают одинаковый результат.
static int binaryNameSearchChunk(Task* arr, int count, const std::string& name) {
    std::string key = lowerName(name);
    if (key.empty()) {
        return count;
    }
    int capacity = 0;
    for (int i = 0; i < count; ++i) {
        if (arr[i].name.size() >= key.size()) {
            capacity += static_cast<int>(arr[i].name.size() - key.size() + 1);
        }
    }
    if (!capacity) {
        return 0;
    }
    std::unique_ptr<Task[]> entries(new Task[capacity]{});
    int size = 0;
    for (int i = 0; i < count; ++i) {
        std::string text = lowerName(arr[i].name);
        if (text.size() < key.size()) {
            continue;
        }
        for (size_t pos = 0; pos <= text.size() - key.size(); ++pos) {
            // Не индексируем части UTF-8 символов и ключи с внешними пробелами.
            if ((static_cast<unsigned char>(text[pos]) & 0xC0) == 0x80 || text[pos] == ' ' ||
                text[pos + key.size() - 1] == ' ') {
                continue;
            }
            size_t end = pos + key.size();
            if (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
                continue;
            }
            entries[size].id = i;
            entries[size++].name = text.substr(pos, key.size());
        }
    }
    if (!size) {
        return 0;
    }
    sortTaskArray(entries.get(), size, "normalized", "quick", true);
    std::unique_ptr<SearchTask[]> copy(new SearchTask[size]);
    for (int i = 0; i < size; ++i) {
        copy[i] = convert(entries[i]);
    }
    int pos = Search::binary_Search_By_NAME_Exact(copy.get(), size, key);
    if (pos < 0) {
        return 0;
    }
    int first = pos, last = pos;
    while (first > 0 && copy[first - 1].name == key) {
        --first;
    }
    while (last + 1 < size && copy[last + 1].name == key) {
        ++last;
    }
    std::unique_ptr<bool[]> matched(new bool[count]{});
    for (int i = first; i <= last; ++i) {
        matched[copy[i].id] = true;
    }
    int found = 0;
    for (int i = 0; i < count; ++i) {
        if (matched[i]) {
            arr[found++] = arr[i];
        }
    }
    return found;
}

// Ограничиваем размер временного индекса, сохраняя порядок и точность поиска.
int binaryNameSearch(Task* arr, int count, const std::string& name) {
    constexpr int CHUNK = 512;
    int found = 0;
    for (int offset = 0; offset < count; offset += CHUNK) {
        int size = count - offset < CHUNK ? count - offset : CHUNK;
        int matches = binaryNameSearchChunk(arr + offset, size, name);
        for (int i = 0; i < matches; ++i) {
            if (found != offset + i) {
                arr[found] = std::move(arr[offset + i]);
            }
            ++found;
        }
    }
    return found;
}

int topTasks(Task* arr, int count, int n, bool useTree) {
    if (n > count) {
        n = count;
    }
    if (n <= 0) {
        return 0;
    }
    if (!useTree) {
        sortTaskArray(arr, count, "top", "quick", true);
        return n < count ? n : count;
    }
    BST tree;
    // Перемешивание порядка вставки снижает риск вырождения обычного BST.
    std::unique_ptr<int[]> order(new int[count]);
    for (int i = 0; i < count; ++i) {
        order[i] = i;
    }
    std::mt19937 generator(2026);
    for (int i = count - 1; i > 0; --i) {
        std::uniform_int_distribution<int> pick(0, i);
        int j = pick(generator), tmp = order[i];
        order[i] = order[j];
        order[j] = tmp;
    }
    for (int k = 0; k < count; ++k) {
        int i = order[k];
        SearchTask task = convert(arr[i]);
        task.addiction_id = i; // Индекс исходной задачи, а не зависимость.
        tree.insert(task);
    }
    int found = 0;
    std::unique_ptr<SearchTask[]> top(tree.extractTopN(n, found));
    std::unique_ptr<Task[]> result(new Task[found]);
    for (int i = 0; i < found; ++i) {
        result[i] = arr[top[i].addiction_id];
    }
    for (int i = 0; i < found; ++i) {
        arr[i] = result[i];
    }
    return found;
}
