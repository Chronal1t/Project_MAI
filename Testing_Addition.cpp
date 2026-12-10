#include <iostream>
#include "Addition.h"
using namespace std;


int main()
{
    int** Matr = new int*[5];
    for (int i = 0; i < 5; i++)
    {
        Matr[i] = new int[5];
    }

    cout << "\nТест 1\n";
    int Matr1[5][5] = {{0,1,0,0,0},
                       {0,0,1,0,0},
                       {0,0,0,1,0},
                       {0,0,0,0,1},
                       {0,1,0,0,0},
                      };

    for (int i = 0; i < 5; i++)
    {
        for (int j = 0; j < 5; j++)
        {
                Matr[i][j] = Matr1[i][j];
        }
    }

    cout << Addit(Matr, 5);

    cout << "\nТест 2\n";
    int Matr2[5][5] = {{0,1,0,0,0},
                       {1,0,0,0,0},
                       {0,0,0,1,0},
                       {0,0,0,0,0},
                       {0,0,0,0,0}
                      };

    for (int i = 0; i < 5; i++)
    {
        for (int j = 0; j < 5; j++)
        {
                Matr[i][j] = Matr2[i][j];
        }
    }
    
    cout << Addit(Matr, 5);

    cout << "\nТест 3\n";
    int Matr3[5][5] = {{0,0,0,0,0},
                       {0,0,0,0,0},
                       {0,0,0,0,0},
                       {0,0,0,0,0},
                       {0,0,0,0,0}
                      };

    for (int i = 0; i < 5; i++)
    {
        for (int j = 0; j < 5; j++)
        {
                Matr[i][j] = Matr3[i][j];
        }
    }
    
    cout << Addit(Matr, 5);

    
    cout << "\nТест 4\n";
    int Matr4[5][5] = {{0,1,1,1,0},
                       {0,0,0,0,1},
                       {0,0,0,0,1},
                       {0,0,0,0,1},
                       {1,0,0,0,0}
                      };

    for (int i = 0; i < 5; i++)
    {
        for (int j = 0; j < 5; j++)
        {
                Matr[i][j] = Matr4[i][j];
        }
    }
    
    cout << Addit(Matr, 5);

    cout << "\nТест 5\n";
    int Matr5[5][5] = {{0,1,0,0,0},
                       {0,0,1,0,0},
                       {0,0,0,0,0},
                       {0,0,0,0,1},
                       {0,0,0,1,0}
                      };

    for (int i = 0; i < 5; i++)
    {
        for (int j = 0; j < 5; j++)
        {
                Matr[i][j] = Matr5[i][j];
        }
    }
    
    cout << Addit(Matr, 5);

    for (int i =0 ; i<5; i++)
    {
        delete[] Matr[i];
    }
    delete[] Matr;
    return 0;
}