#include "validation.h"

using namespace std;

// Проверка последовательностей UTF-8 (без нормализации текста)
bool isValidUtf8(const string& text) {
    size_t i = 0;
    while (i < text.size()) {
        unsigned char first = static_cast<unsigned char>(text[i++]);
        if (first < 0x80) {
            continue;
        }

        int remaining;
        unsigned int codePoint;
        unsigned int minimum;
        if (first >= 0xC2 && first <= 0xDF) {
            remaining = 1;
            codePoint = first & 0x1F;
            minimum = 0x80;
        } else if (first >= 0xE0 && first <= 0xEF) {
            remaining = 2;
            codePoint = first & 0x0F;
            minimum = 0x800;
        } else if (first >= 0xF0 && first <= 0xF4) {
            remaining = 3;
            codePoint = first & 0x07;
            minimum = 0x10000;
        } else {
            return false;
        }

        if (text.size() - i < static_cast<size_t>(remaining)) {
            return false;
        }
        for (int j = 0; j < remaining; ++j) {
            unsigned char c = static_cast<unsigned char>(text[i++]);
            if ((c & 0xC0) != 0x80) {
                return false;
            }
            codePoint = (codePoint << 6) | (c & 0x3F);
        }
        if (codePoint < minimum || codePoint > 0x10FFFF ||
            (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
            return false;
        }
    }
    return true;
}

// Проверка названия задачи
bool isValidTitle(const string& title) {
    if (title.empty() || title.length() > 200 || !isValidUtf8(title) ||
        title.find_first_not_of(" \t\r\n") == string::npos) {
        return false;
    }

    for (unsigned char c : title) {
        if (c < 32 || c == 127) {
            return false;
        }
    }

    return true;
}

// Проверка приоритета
bool isValidPriority(const string& priority) {
    return priority.length() == 1 && priority[0] >= '1' && priority[0] <= '5';
}

// Проверка дедлайна
bool isValidDeadline(const string& deadline) {
    int daysInMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (deadline.empty()) {
        return true;
    }

    if (deadline.length() != 10) {
        return false;
    }

    if (deadline[4] != '-' || deadline[7] != '-') {
        return false;
    }

    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            continue;
        }

        if (deadline[i] < '0' || deadline[i] > '9') {
            return false;
        }
    }

    int year = stoi(deadline.substr(0, 4));
    int month = stoi(deadline.substr(5, 2));
    int day = stoi(deadline.substr(8, 2));

    if (year <= 0) {
        return false;
    }

    if (month < 1 || month > 12) {
        return false;
    }

    // Проверка високосного года
    if ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) {
        daysInMonth[1] = 29;
    }

    if (day < 1 || day > daysInMonth[month - 1]) {
        return false;
    }

    return true;
}

// Проверка идентификатора
bool isValidId(const string& id) {
    if (id.empty()) {
        return false;
    }

    if (id.find_first_not_of("0123456789") != string::npos) {
        return false;
    }

    try {
        int value = stoi(id);

        if (value <= 0) {
            return false;
        }
    } catch (...) {
        return false;
    }

    return true;
}
