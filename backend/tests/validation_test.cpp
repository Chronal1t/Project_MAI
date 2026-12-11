#include "validation.h"
#include <iostream>
#include <limits>

using namespace std;

int total = 0;
int passed = 0;

void check(const char* name, bool actual, bool expected) {
    ++total;
    if (actual == expected) {
        ++passed;
        cout << "[OK]   " << name << '\n';
    } else {
        cout << "[FAIL] " << name << '\n';
    }
}

int main() {
    check("Title: normal", isValidTitle("Learn C++"), true);
    check("Title: Russian", isValidTitle(u8"Учить C++"), true);
    check("Title: quotes", isValidTitle("Read \"book\""), true);
    check("Title: empty", isValidTitle(""), false);
    check("Title: spaces", isValidTitle("   "), false);
    check("Title: newline", isValidTitle("A\nB"), false);
    check("Title: 200 bytes", isValidTitle(string(200, 'a')), true);
    check("Title: 201 bytes", isValidTitle(string(201, 'a')), false);
    check("Title: DEL", isValidTitle("A\x7F"), false);
    check("Title: null", isValidTitle(string("a\0b", 3)), false);
    check("Title: UTF8 4-byte", isValidTitle("\xF0\x9F\x98\x80"), true);
    check("Title: invalid lead", isValidTitle("\xFF"), false);
    check("Title: truncated", isValidTitle("\xD0"), false);
    check("Title: invalid continuation", isValidTitle("\xD0\x41"), false);
    check("Title: overlong", isValidTitle("\xE0\x80\xAF"), false);
    check("Title: surrogate", isValidTitle("\xED\xA0\x80"), false);
    check("Title: above Unicode limit", isValidTitle("\xF4\x90\x80\x80"), false);
    check("Title: highest scalar", isValidTitle("\xF4\x8F\xBF\xBF"), true);
    check("UTF8: overlong 2-byte", isValidUtf8("\xC0\xAF"), false);
    check("UTF8: stray continuation", isValidUtf8("\x80"), false);
    check("Priority: 1", isValidPriority("1"), true);
    check("Priority: 5", isValidPriority("5"), true);
    check("Priority: 0", isValidPriority("0"), false);
    check("Priority: 6", isValidPriority("6"), false);
    check("Priority: 99", isValidPriority("99"), false);
    check("Priority: abc", isValidPriority("abc"), false);
    check("Priority: empty", isValidPriority(""), false);
    check("Priority: decimal", isValidPriority("1.5"), false);
    check("Deadline: empty", isValidDeadline(""), true);
    check("Deadline: December", isValidDeadline("2026-12-31"), true);
    check("Deadline: February", isValidDeadline("2026-02-28"), true);
    check("Deadline: not leap", isValidDeadline("2026-02-29"), false);
    check("Deadline: leap", isValidDeadline("2028-02-29"), true);
    check("Deadline: 1900", isValidDeadline("1900-02-29"), false);
    check("Deadline: 2000", isValidDeadline("2000-02-29"), true);
    check("Deadline: April 31", isValidDeadline("2026-04-31"), false);
    check("Deadline: month 0", isValidDeadline("2026-00-15"), false);
    check("Deadline: month 13", isValidDeadline("2026-13-15"), false);
    check("Deadline: day 0", isValidDeadline("2026-01-00"), false);
    check("Deadline: year 0", isValidDeadline("0000-01-01"), false);
    check("Deadline: letters", isValidDeadline("2026-ab-01"), false);
    check("Deadline: wrong format", isValidDeadline("10.12.2026"), false);
    check("Deadline: max year", isValidDeadline("9999-12-31"), true);
    check("ID: 1", isValidId("1"), true);
    check("ID: 123", isValidId("123"), true);
    check("ID: 0", isValidId("0"), false);
    check("ID: negative", isValidId("-5"), false);
    check("ID: letters", isValidId("1abc"), false);
    check("ID: empty", isValidId(""), false);
    check("ID: INT_MAX", isValidId(to_string(numeric_limits<int>::max())), true);
    check("ID: overflow", isValidId(to_string(numeric_limits<int>::max()) + "0"), false);
    check("ID: spaces", isValidId(" 1"), false);
    cout << "\nValidation: " << passed << '/' << total << '\n';
    return passed == total ? 0 : 1;
}
