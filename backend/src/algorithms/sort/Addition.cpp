#include <iostream>
#include "Addition.h"
using namespace std;

bool find(stack<int> s, int target) 
{ 
    while (!s.empty()) 
    {
        if (s.top() == target) 
        {
            return true;
        }
        s.pop();
    }
    return false;
}

void DFS(int index, int **Matr1, int Size, bool* visit, bool &F, stack<int> &stack)
{     
    if (visit[index] && find(stack, index))
    {
        F = true;
    }  
    if (F || visit[index])
    {
        return;
    }   
    stack.push(index);
    visit[index] = true;
    for (int i = 0; i < Size; i++)
    {
        if (Matr1[index][i] != 0)
        {
            DFS(i, Matr1, Size, visit, F, stack);
        }
    }
    stack.pop();
}

bool Addit(int **Matr1, int Size)
{
    bool Flag =false;
    bool *visit = new bool[Size];
    stack<int> s;
    for (int i = 0; i < Size; i++)
    {
        visit[i] = false;
    }
    
    for (int i = 0; i < Size && !Flag; i++)
    {
        if (!visit[i]) 
        {
            DFS(i, Matr1, Size, visit, Flag, s);
        }
    }
    

    while (!s.empty())
    {
        s.pop();
    }

    delete[] visit;
    return Flag;
}