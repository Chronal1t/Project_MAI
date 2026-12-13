#include <iostream>
#include "Sort.h"
using namespace std;

#define N 20

Task Create_Task(int Arg1, string Arg2, int Arg3, bool Arg4, string Arg5, int Arg6, int Arg7)
{
    Task t;
    t.id = Arg1;
    t.name = Arg2;
    t.priority = Arg3;
    t.status= Arg4; 
    t.deadline= Arg5;
    t.id_human= Arg6;
    t.id_team= Arg7;
    return t;
}// Create_Task

void Print_Task_lst(Task* A, int size)
{
    for (int i =0 ; i  < size; i++)
    {
        cout << "Task " 
             << A[i].id << ' ' 
             << A[i].name << ' '
             << A[i].priority << ' '
             << A[i].status << ' ' 
             << A[i].deadline << ' '
             << A[i].id_human << ' '
             << A[i].id_team << endl;
    }// for i
}// Print_Task_lst

int main()
{
    Task List[N] ={
        Create_Task( 7, "gamma",  2, true,  "2024-07-07", 70, 700),
        Create_Task( 3, "alpha",  1, false, "2024-03-03", 30, 300),
        Create_Task( 9, "iota",   3, true,  "2024-09-09", 90, 900),
        Create_Task( 1, "beta",   2, false, "2024-01-01", 10, 100),
        Create_Task( 5, "delta",  1, true,  "2024-05-05", 50, 500),
        Create_Task( 8, "theta",  3, false, "2024-08-08", 80, 800),
        Create_Task( 2, "epsilon",2, true,  "2024-02-02", 20, 200),
        Create_Task( 6, "zeta",   1, false, "2024-06-06", 60, 600),
        Create_Task(10, "kappa",  3, true,  "2024-10-10", 100,100),
        Create_Task( 4, "eta",    2, false, "2024-04-04", 40, 400),
        Create_Task( 3, "Альфа",   1, true,  "2025-02-14", 15, 250),
        Create_Task( 8, "Гамма",   3, false, "2025-11-03", 82, 410),
        Create_Task( 1, "Йота",    2, true,  "2025-06-21", 47, 930),
        Create_Task(10, "Бетта",   3, false, "2025-01-09",  5, 120),
        Create_Task( 6, "Дельта",  2, true,  "2025-08-30", 63, 570),
        Create_Task( 4, "Этта",    1, false, "2025-04-17", 29, 680),
        Create_Task( 9, "Эпсилон", 3, true,  "2025-12-05", 91, 340),
        Create_Task( 2, "зета",    2, false, "2025-03-12", 18, 760),
        Create_Task( 7, "карра",   1, true,  "2025-09-28", 74, 190),
        Create_Task( 5, "этта",    1, false, "2025-07-07", 52, 880)
    };

    cout << "\nВОЗРОСТАНИЕ\n";
    cout << "\nQuicksort\n";
    cout << "\nname\n";
    QuickSort(List, "name", N, 1);
    Print_Task_lst(List, N);
    cout << "\npriority\n";
    QuickSort(List, "priority", N, 1);
    Print_Task_lst(List, N);
    cout << "\ndeadline\n";
    QuickSort(List, "deadline", N, 1);
    Print_Task_lst(List, N);



    cout <<"\nInsertionSort\n";
    cout << "\nname\n";
    InsertionSort(List, "name", N, 1);
    Print_Task_lst(List, N);
    cout << "\npriority\n";
    InsertionSort(List, "priority", N, 1);
    Print_Task_lst(List, N);
    cout << "\ndeadline\n";
    InsertionSort(List, "deadline", N, 1);
    Print_Task_lst(List, N);



    cout <<"\nMergeSort\n";
    cout << "\nname\n";
    MergeSort(List, "name", N, 1);
    Print_Task_lst(List, N);
    cout << "\npriority\n";
    MergeSort(List, "priority", N, 1);
    Print_Task_lst(List, N);
    cout << "\ndeadline\n";
    MergeSort(List, "deadline", N, 1);
    Print_Task_lst(List, N);




    cout << "\nУБЫВАНИЕ\n";
    cout << "\nQuicksort\n";
    cout << "\nname\n";
    QuickSort(List, "name", N, 0);
    Print_Task_lst(List, N);
    cout << "\npriority\n";
    QuickSort(List, "priority", N, 0);
    Print_Task_lst(List, N);
    cout << "\ndeadline\n";
    QuickSort(List, "deadline", N, 0);
    Print_Task_lst(List, N);

    cout <<"\nInsertionSort\n";
    cout << "\nname\n";
    InsertionSort(List, "name", N, 0);
    Print_Task_lst(List, N);
    cout << "\npriority\n";
    InsertionSort(List, "priority", N, 0);
    Print_Task_lst(List, N);
    cout << "\ndeadline\n";
    InsertionSort(List, "deadline", N, 0);
    Print_Task_lst(List, N);


    cout <<"\nMergeSort\n";
    cout << "\nname\n";
    MergeSort(List, "name", N, 0);
    Print_Task_lst(List, N);
    cout << "\npriority\n";
    MergeSort(List, "priority", N, 0);
    Print_Task_lst(List, N);
    cout << "\ndeadline\n";
    MergeSort(List, "deadline", N, 0);
    Print_Task_lst(List, N);

    cout << "ПОЛЯ НЕ СУЩЕСТВУЕТ\n";
    cout << "\nQuicksort\n";
    QuickSort(List, "deadlie", N, 0);
    cout <<"\nInsertionSort\n";
    InsertionSort(List, "deadlie", N, 0);
    cout <<"\nMergeSort\n";
    MergeSort(List, "deadlie", N, 0);


    return 0;
}// main