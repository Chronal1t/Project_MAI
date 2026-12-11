#pragma once
#include <stack>

bool find(std::stack<int> s, int target);
void DFS(int index, int **Matr1, int Size, bool* visit, bool &F, std::stack<int> &stack);
bool Addit(int **Matr1, int Size);