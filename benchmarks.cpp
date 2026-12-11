#include <iostream>
#include <chrono>
#include <random>
#include "Search.h"
#include "BST.h"
#include "Sort.h"

/*g++ -std=c++14 -O2 -Iinclude benchmarks.cpp src/Search.cpp src/BST.cpp src/Sort.cpp -o benchmark.exe
./benchmark.exe | tee benchmark_results.txt*/

using namespace std;
using Clock = chrono::steady_clock;

const int searchRuns = 1000;
const int topN = 10;
volatile int searchResult = 0;

double elapsedMs(Clock::time_point start)
{
    return chrono::duration<double, milli>(Clock::now() - start).count();
}

void copyTasks(const Task* source, Task* destination, int size)
{
    for (int i = 0; i < size; ++i)
    {
        destination[i] = source[i];
    }
}

void generateTasks(Task* tasks, int size, mt19937& generator)
{
    const string deadlines[] = {
        "2026-12-01", "2026-12-10", "2026-12-20"
    };

    uniform_int_distribution<int> priority(1, 5);
    uniform_int_distribution<int> date(0, 2);

    for (int i = 0; i < size; ++i)
    {
        tasks[i].id = i + 1;
        tasks[i].name = "Task " + to_string(i + 1);
        tasks[i].priority = priority(generator);
        tasks[i].deadline = deadlines[date(generator)];
        tasks[i].status = false;
        tasks[i].id_human = 1;
        tasks[i].id_team = 1;
        tasks[i].addiction_id = 0;
    }

    // Перемешиваем задачи перед замерами.
    for (int i = size - 1; i > 0; --i)
    {
        uniform_int_distribution<int> index(0, i);
        SWAP(tasks, i, index(generator));
    }
}

int main()
{
    const int sizes[] = {100, 500, 1000, 5000, 10000, 50000};
    const string fields[] = {"priority", "deadline", "name"};
    mt19937 generator(42);

    for (int size : sizes)
    {
        Task* tasks = new Task[size];
        Task* copy = new Task[size];
        generateTasks(tasks, size, generator);

        // 1. Линейный поиск. ID -1 отсутствует в массиве.
        auto start = Clock::now();
        for (int i = 0; i < searchRuns; ++i)
        {
            searchResult = Search::linear_Search_By_Id(tasks, size, -1);
        }
        double linearTime = elapsedMs(start) / searchRuns;

        // 2. Подготовка массива для бинарного поиска.
        copyTasks(tasks, copy, size);
        start = Clock::now();
        QuickSort(copy, "id", size, true);
        double prepareTime = elapsedMs(start);

        // 3. Бинарный поиск в отсортированном массиве.
        start = Clock::now();
        for (int i = 0; i < searchRuns; ++i)
        {
            searchResult = Search::binary_Search_By_Id(copy, size, -1);
        }
        double binaryTime = elapsedMs(start) / searchRuns;

        // 4. Топ-10 через построение BST.
        start = Clock::now();
        BST tree;
        for (int i = 0; i < size; ++i)
        {
            tree.insert(tasks[i]);
        }

        int count = 0;
        Task* treeTop = tree.extractTopN(topN, count);
        double bstTime = elapsedMs(start);

        // 5. Топ-10 через полную сортировку.
        copyTasks(tasks, copy, size);
        start = Clock::now();

        // Стабильные проходы от младшего ключа к старшему.
        // Итоговый порядок совпадает с BST: приоритет, дедлайн, ID.
        MergeSort(copy, "id", size, true);
        MergeSort(copy, "deadline", size, true);
        MergeSort(copy, "priority", size, true);

        Task* sortTop = new Task[topN];
        copyTasks(copy, sortTop, topN);
        double fullSortTime = elapsedMs(start);

        // Сравниваем результаты после замера.
        bool same = count == topN;
        for (int i = 0; same && i < topN; ++i)
        {
            same = treeTop[i].id == sortTop[i].id;
        }

        delete[] treeTop;
        delete[] sortTop;

        if (!same)
        {
            cerr << "Top-10 mismatch for size " << size << '\n';
            delete[] copy;
            delete[] tasks;
            return 1;
        }

        cout << "\nSize " << size << " (ms)\n"
             << "Linear per call: " << linearTime << '\n'
             << "Binary per call: " << binaryTime << '\n'
             << "Sort by ID: " << prepareTime << '\n'
             << "Top 10 BST: " << bstTime << '\n'
             << "Top 10 full sort: " << fullSortTime << '\n'
             << "Field\tQuickSort\tInsertionSort\tMergeSort\n";

        // 6. Для каждой сортировки берём свежую копию массива.
        for (const string& field : fields)
        {
            copyTasks(tasks, copy, size);
            start = Clock::now();
            QuickSort(copy, field, size, true);
            double quickTime = elapsedMs(start);

            copyTasks(tasks, copy, size);
            start = Clock::now();
            InsertionSort(copy, field, size, true);
            double insertionTime = elapsedMs(start);

            copyTasks(tasks, copy, size);
            start = Clock::now();
            MergeSort(copy, field, size, true);
            double mergeTime = elapsedMs(start);

            cout << field << '\t'
                 << quickTime << '\t'
                 << insertionTime << '\t'
                 << mergeTime << '\n';
        }

        delete[] copy;
        delete[] tasks;
        cout << flush;
    }
}
/*g++ -std=c++14 -O2 -Iinclude benchmarks.cpp src/Search.cpp src/BST.cpp src/Sort.cpp -o benchmark.exe && ./benchmark.exe | tee benchmark_results_updated.txt*/