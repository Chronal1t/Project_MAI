#include "Search.h"

using namespace std;

string Search::normalize(const string& s) {
    if (s.empty())
    {
        return ""; // Если строка пустая, сразу выходим
    }
    string res = s;

    // 1. Ищем пробелы в начале
    std::size_t start = 0;
    while (start < res.length() && (res[start] == ' ' || res[start] == '\t' || res[start] == '\n' || res[start] == '\r'))
    {
        start++;
    }

    // Если вся строка состоит из пробелов
    if (start == res.length())
    {
        return "";
    }

    // 2. Ищем пробелы в конце
    std::size_t end = res.length() - 1;
    while (end > start && (res[end] == ' ' || res[end] == '\t' || res[end] == '\n' || res[end] == '\r'))
    {
        end--;
    }

    // 3. Собираем новую строку (от start до end включительно)
    /*string result = "";
    for (std::size_t i = start; i <= end; i++)
    {
        // Перевод в нижний регистр
        char c = res[i];
        if (c >= 'A' && c <= 'Z') {
            c = c + ('a' - 'A'); // Превращаем 'A' в 'a'
        }
        result += c;
    }

    return result;*/
    const string upper = u8"АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ";
    const string lower = u8"абвгдеёжзийклмнопрстуфхцчшщъыьэюя";
    string result;

    for (std::size_t i = start; i <= end; i++)
    {
        char c = res[i];

        if (c >= 'A' && c <= 'Z')
        {
          c = c + ('a' - 'A');
        }

        if (i < end)
        {
            string letter = res.substr(i, 2);
           size_t position = upper.find(letter);

           if (position != string::npos && position%2==0)
          {
             result += lower.substr(position, 2);
             i++;
                continue;
            }
        }

        result += c;
    }

    return result;
}



int* Search::linear_Search_By_Name(const Task* tasks, int size,
                                   const string& word, int& count) {
    string needle = normalize(word);//приводим в нормальный вид
    count = 0;
    int* result = new int[size];

    for (int i = 0; i < size; ++i)
    {
        if (normalize(tasks[i].name).find(needle) != string::npos)
        // проверяем наличие слова
        {
            result[count++] = i;
        }
    }
    return result;
}

int* Search::linear_Search_By_Human(const Task* tasks, int size,
                                    int humanId, int& count) {
    count = 0;
    int* result = new int[size];

    for (int i = 0; i < size; ++i)
    {
        if (tasks[i].id_human == humanId)
        {
            result[count++] = i;
        }
    }
    return result;
}

int* Search::linear_Search_By_Team(const Task* tasks, int size,
                                   int teamId, int& count) {
    count = 0;
    int* result = new int[size];

    for (int i = 0; i < size; ++i)
    {
        if (tasks[i].id_team == teamId)
        {
            result[count++] = i;
        }
    }
    return result;
}

int Search::linear_Search_By_Id(const Task* tasks, int size, int targetId)
{
    for (int i = 0; i < size; ++i)
    {
        if (tasks[i].id == targetId)
        {
            return i;
        }
    }
    return -1;
}

int Search::binary_Search_By_Id(const Task* sortedTasks, int size, int targetId) {
    int left = 0;
    int right = size - 1;

    while (left <= right)
    {
        int mid = left + (right - left) / 2;
        if (sortedTasks[mid].id == targetId)
        {
            return mid;
        }
        else if (sortedTasks[mid].id < targetId)
        {
            left = mid + 1;
        }
        else
        {
            right = mid - 1;
        }
    }
    return -1;
}

int Search::binary_Search_By_NAME_Exact(const Task* sortedTasks, int size,
                                        const string& name) {
    string target = normalize(name);
    int left = 0;
    int right = size - 1;

    while (left <= right) {
        int mid = left + (right - left) / 2;

        string cur = normalize(sortedTasks[mid].name);
        if (cur == target)
        {
            return mid;
        }
        else if (cur < target)
        {
            left = mid + 1;
        }
        else
        {
            right = mid - 1;
        }
    }
    return -1;
}