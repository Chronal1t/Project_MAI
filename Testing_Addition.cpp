#include <iostream>
#include "Addition.h"
using namespace std;


int main()
{
    int** Matr1 = new int*[5];
    for (int i = 0; i < 5; i++)
    {
        Matr1[i] = new int[5];
    }

    int Matr[5][5] = {{0,1,0,0,0},
                      {0,0,1,0,0},
                      {0,0,0,1,0},
                      {0,0,0,0,1},
                      {0,1,0,0,0},
                      };

    for (int i = 0; i < 5; i++)
    {
        for (int j = 0; j < 5; j++)
        {
                Matr1[i][j] = Matr[i][j];
        }
    }

    cout << Addit(Matr1, 5);
    
    for (int i =0 ; i<5; i++)
    {
        delete[] Matr1[i];
    }
    delete[] Matr1;
    return 0;
}