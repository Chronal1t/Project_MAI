#include <iostream>
#include <cassert>
#include "Task.h"
#include "Search.h"
#include "BST.h"
#include "Sort.h"

using namespace std;

// --- ТЕСТЫ ПОИСКА ---

void test_linear_search() {
    const Task tasks[] = {
        {1, "  Buy MILK  ", 3, "2026-01-01", false, 1, 1},
        {2, "Fix car", 2, "2026-01-02", false, 1, 1},
        {3, "milk the cow", 1, "2026-01-03", false, 2, 2}
    };

    // Ищем "milk" (должен найти 1-ю и 3-ю задачу, регистр и пробелы не важны)
    int count;
    int* res = Search::linear_Search_By_Name(tasks, 3, "milk", count);
    assert(count == 2);
    assert(res[0] == 0); // Первая задача
    assert(res[1] == 2); // Третья задача
    delete[] res;

    // Ищем ID=2 (должен вернуть индекс 1)
    int id_idx = Search::linear_Search_By_Id(tasks, 3, 2);
    assert(id_idx == 1);

    // Ищем несуществующий ID
    int no_id_idx = Search::linear_Search_By_Id(tasks, 3, 99);
    assert(no_id_idx == -1);

    cout << "Test Linear Search: PASSED" << endl;
}

void test_binary_search() {
    // ВАЖНО: Для бинарного поиска список должен быть отсортирован по ID!
    const Task sortedTasks[] = {
        {1, "Task A", 3, "2026-01-01", false, 1, 1},
        {2, "Task B", 2, "2026-01-02", false, 1, 1},
        {3, "Task C", 1, "2026-01-03", false, 2, 2},
        {4, "Task D", 5, "2026-01-04", false, 2, 2}

    };

    // Ищем существующий ID=3 (индекс 2)
    int idx = Search::binary_Search_By_Id(sortedTasks, 4, 3);
    assert(idx == 2);

    // Ищем несуществующий ID=5
    int no_idx = Search::binary_Search_By_Id(sortedTasks, 4, 5);
    assert(no_idx == -1);

    cout << "Test Binary Search: PASSED" << endl;
}

// --- ТЕСТЫ BST ---

void test_bst() {
    BST tree;

    // Вставляем в разном порядке
    tree.insert({1, "Low", 3, "2026-03-01", false, 1, 1});
    tree.insert({2, "High", 1, "2026-01-01", false, 1, 1});
    tree.insert({3, "Medium", 2, "2026-02-01", false, 1, 1});

    // Достаем топ-2
    int count;
    Task* top2 = tree.extractTopN(2, count);
    assert(count == 2);

    // Первым должен идти High (приоритет 1), вторым Medium (приоритет 2)
    assert(top2[0].id == 2);
    assert(top2[1].id == 3);

    // Достаем больше, чем есть (должны получить все 3)
    Task* top10 = tree.extractTopN(10, count);
    assert(count == 3);

    // Проверка пустого дерева
    BST emptyTree;
    Task* emptyRes = emptyTree.extractTopN(5, count);
    assert(count == 0);

    delete[] top2;
    delete[] top10;
    delete[] emptyRes;

    cout << "Test BST: PASSED" << endl;
}

// --- ТЕСТЫ СОРТИРОВКИ ---

void test_sort(void (*sortTasks)(Task*, string, int, bool)) {
    const int size = 4;
    const Task original[size] = {
        {1, "Write report", 3, "2026-03-03", false, 1, 2, 0},
        {2, "Buy milk", 1, "2026-03-04", true, 1, 3, 1},
        {3, "Fix car", 2, "2026-03-01", false, 2, 1, 0},
        {4, "Call team", 1, "2026-03-01", true, 2, 4, 3}
    };

    const string fields[] = {"priority", "deadline", "name"};
    const int priorities[size] = {1, 1, 2, 3};
    const string deadlines[size] = {
        "2026-03-01", "2026-03-01", "2026-03-03", "2026-03-04"
    };
    const string names[size] = {"Buy milk", "Call team", "Fix car", "Write report"};

    const bool directions[] = {true, false};

    for (const string& field : fields) {
        for (bool ascending : directions) {
            Task tasks[size];
            bool seen[size] = {};

            // Для каждого запуска берём исходный порядок задач.
            for (int i = 0; i < size; ++i) {
                tasks[i] = original[i];
            }

            sortTasks(tasks, field, size, ascending);

            for (int i = 0; i < size; ++i) {
                int expected = ascending ? i : size - 1 - i;

                // Проверяем порядок по выбранному полю.
                if (field == "priority") {
                    assert(tasks[i].priority == priorities[expected]);
                } else if (field == "deadline") {
                    assert(tasks[i].deadline == deadlines[expected]);
                } else {
                    assert(tasks[i].name == names[expected]);
                }

                // Каждая задача должна остаться в массиве ровно один раз.
                int originalIndex = tasks[i].id - 1;
                assert(originalIndex >= 0 && originalIndex < size);
                assert(!seen[originalIndex]);
                seen[originalIndex] = true;

                const Task& task = original[originalIndex];
                assert(tasks[i].name == task.name);
                assert(tasks[i].priority == task.priority);
                assert(tasks[i].deadline == task.deadline);
                assert(tasks[i].status == task.status);
                assert(tasks[i].id_team == task.id_team);
                assert(tasks[i].id_human == task.id_human);
                assert(tasks[i].addiction_id == task.addiction_id);
            }
        }
    }

    // Пустой массив и массив из одной задачи.
    sortTasks(nullptr, "priority", 0, true);
    Task single = original[0];
    sortTasks(&single, "priority", 1, true);
    assert(single.id == original[0].id);
    assert(single.priority == original[0].priority);
}

int main() {
    cout << "--- Running all tests ---" << endl;

    test_linear_search();
    test_binary_search();
    test_bst();

    test_sort(QuickSort);
    cout << "Test QuickSort: PASSED" << endl;
    test_sort(InsertionSort);
    cout << "Test InsertionSort: PASSED" << endl;
    test_sort(MergeSort);
    cout << "Test MergeSort: PASSED" << endl;

    cout << "--- All tests passed! ---" << endl;
    return 0;
}