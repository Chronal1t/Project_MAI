#include "Sort.h"
#include "Search.h"
#include <iostream>

#include <stdexcept>

/*g++ -std=c++14 -Iinclude test.cpp src/Search.cpp src/BST.cpp src/Sort.cpp -o test_app.exe && ./test_app.exe*/
using namespace std;

#define INFINITY 1000000000


void SWAP(Task* Arg1, int Arg2, int Arg3)
{
    Task temp = Arg1[Arg2];
    Arg1[Arg2] = Arg1[Arg3];
    Arg1[Arg3] = temp;
}// SWAP

int type_to_code(int Arg1)
{
    //1 - int
    //2 - string
    //3 - bool
    switch (Arg1)
    {
    case 0:
        return 1;
    case 1:
        return 2;
    case 2:
        return 1;
    case 4:
        return 2;
    case 5:
        return 1;
    case 6:
        return 1;
    case 7:
        return 1;
    default:
        return -1;
    }//switch
}//type_to_code

int translate_to_number(string Arg1)
{
    if (Arg1 == "id")
    {
        return 0;
    }// if
    if (Arg1 == "name")
    {
        return 1;
    }// if
    if (Arg1 == "priority")
    {
        return 2;
    }// if
    if (Arg1 == "deadline")
    {
        return 4;
    }// if
    if (Arg1 == "id_human")
    {
        return 5;
    }// if
    if (Arg1 == "id_team")
    {
        return 6;
    }// if
    if (Arg1 == "addiction_id")
    {
        return 7;
    }// if
    return -1;
}// translate_to_number

int getattr_int(Task &Arg1, int Arg2)
{
    switch (Arg2)
    {
    case 0:
        return Arg1.id;
    case 2:
        return Arg1.priority;
    case 5:
        return Arg1.id_human;
    case 6:
        return Arg1.id_team;
    case 7:
        return Arg1.addiction_id;
    default:
        throw std::invalid_argument("Unknown integer sort field");    
    }//switch
}//getattr_int

string getattr_string(Task &Arg1, int Arg2)
{
    switch (Arg2)
    {
    case 1:
        return Search::normalize(Arg1.name);
    case 4:
        return Arg1.deadline;
    default:
        throw std::invalid_argument("Unknown string sort field");
    }//switch
}//getattr_string



/*************************************************************************************
*                               Q U I C K  S O R T                                   *
*************************************************************************************/



void QuickSort(Task* Arg1, string Arg2, int Arg3, bool Arg4)
{
    int number = translate_to_number(Arg2);
    int type = type_to_code(number);

    switch(type)
    {
        case 1:
            QuickSort_int(Arg1, number, 0, Arg3-1, Arg4);
            return;
        case 2:
            QuickSort_string(Arg1, number, 0, Arg3-1, Arg4);
            return;
    }// switch
}//QuickSort

void QuickSort_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5)
{
    if (Arg3 >= Arg4)
    {
        return ;
    }// if

    int q = Partition_int(Arg1, Arg2, Arg3, Arg4, Arg5);
    QuickSort_int(Arg1, Arg2, Arg3, q, Arg5);
    QuickSort_int(Arg1, Arg2, q+1, Arg4, Arg5);
}//QuickSort_int

void QuickSort_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5)
{
    if (Arg3 >= Arg4)
    {
        return ;
    }// if

    int q = Partition_string(Arg1, Arg2, Arg3, Arg4, Arg5);
    QuickSort_string(Arg1, Arg2, Arg3, q, Arg5);
    QuickSort_string(Arg1, Arg2, q+1, Arg4, Arg5);
}//QuickSort_string


int Partition_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5)
{
    Task pivot = Arg1[(Arg3+Arg4)/2];
    int key = getattr_int(pivot, Arg2);

    int i = Arg3;
    int j = Arg4;
    while (1)
    {
        while(Arg5 && j >= Arg3 && getattr_int(Arg1[j], Arg2) > key)
        {
            j--;
        }//while

        while(Arg5 && i <= Arg4 && getattr_int(Arg1[i], Arg2) < key)
        {
            i++;
        }//while

        while(!Arg5 && j >= Arg3 && getattr_int(Arg1[j], Arg2) < key)
        {
            j--;
        }//while

        while(!Arg5 && i <= Arg4 && getattr_int(Arg1[i], Arg2) > key)
        {
            i++;
        }//while

        if (i >= j)
        {
            return j;
        }// if
        
        SWAP(Arg1, i, j);
        i++;
        j--;
    }//while
}// Partition_int

int Partition_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5)
{
    Task pivot = Arg1[(Arg3+Arg4)/2];
    string key = getattr_string(pivot, Arg2);

    int i = Arg3;
    int j = Arg4;
    while (1)
    {
        while(Arg5 && j >= Arg3 && getattr_string(Arg1[j], Arg2) > key)
        {
            j--;
        }//while

        while(Arg5 && i <= Arg4 && getattr_string(Arg1[i], Arg2) < key)
        {
            i++;
        }//while

        while(!Arg5 && j >= Arg3 && getattr_string(Arg1[j], Arg2) < key)
        {
            j--;
        }//while

        while(!Arg5 && i <= Arg4 && getattr_string(Arg1[i], Arg2) > key)
        {
            i++;
        }//while

        if (i >= j)
        {
            return j;
        }// if
        
        SWAP(Arg1, i, j);
        i++;
        j--;
    }//while
}// Partition_string





/*************************************************************************************
*                       I N S E R T I O N  S O R T                                   *
*************************************************************************************/


void InsertionSort(Task* Arg1, string Arg2, int Arg3, bool Arg4)
{
    int number = translate_to_number(Arg2);
    int type = type_to_code(number);

    switch(type)
    {
        case 1:
            InsertionSort_int(Arg1, number, Arg3, Arg4);
            return;
        case 2:
            InsertionSort_string(Arg1, number, Arg3, Arg4);
            return;
    }// switch
}//InsertionSort

void InsertionSort_int(Task* Arg1, int Arg2, int Arg3, bool Arg4)
{
    Task temp;
    int key;
    int j;
    for (int i = 1; i < Arg3; i++)
    {
        temp = Arg1[i];
        key = getattr_int(temp, Arg2);
        j = i-1;
        while(Arg4 && j>=0 && getattr_int(Arg1[j], Arg2) > key)
        {
            Arg1[j+1] = Arg1[j];
            j--;
        }// while

        while(!Arg4 && j>=0 && getattr_int(Arg1[j], Arg2) < key)
        {
            Arg1[j+1] = Arg1[j];
            j--;
        }// while
        Arg1[j+1] = temp;
    }//for i
}// InsertionSort_int

void InsertionSort_string(Task* Arg1, int Arg2, int Arg3, bool Arg4)
{
    Task temp;
    string key;
    int j;
    for (int i = 1; i < Arg3; i++)
    {
        temp = Arg1[i];
        key = getattr_string(temp, Arg2);
        j = i-1;
        while(Arg4 && j>=0 && getattr_string(Arg1[j], Arg2) > key)
        {
            Arg1[j+1] = Arg1[j];
            j--;
        }// while

        while(!Arg4 && j>=0 && getattr_string(Arg1[j], Arg2) < key)
        {
            Arg1[j+1] = Arg1[j];
            j--;
        }// while
        Arg1[j+1] = temp;
    }//for i
}// InsertionSort_string






/*************************************************************************************
*                               M E R G E  S O R T                                   *
*************************************************************************************/


void MergeSort(Task* Arg1, string Arg2, int Arg3, bool Arg4)
{
    int number = translate_to_number(Arg2);
    int type = type_to_code(number);

    switch(type)
    {
        case 1:
            MergeSort_int(Arg1, number,0, Arg3-1, Arg4);
            return;
        case 2:
            MergeSort_string(Arg1, number,0, Arg3-1, Arg4);
            return;
    }// switch

}//MergeSort


void MergeSort_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5)
{
    if (Arg3 >= Arg4)
    {
        return ;
    }// if

    int q = (Arg4+Arg3)/2;
    MergeSort_int(Arg1, Arg2, Arg3,q, Arg5);
    MergeSort_int(Arg1, Arg2, 1+q, Arg4, Arg5);
    Merge_int(Arg1, Arg2, Arg3, q, Arg4, Arg5);
}//MergeSort_int

void MergeSort_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5)
{
    if (Arg3 >= Arg4)
    {
        return ;
    }// if

    int q = (Arg4+Arg3)/2;
    MergeSort_string(Arg1, Arg2, Arg3,q, Arg5);
    MergeSort_string(Arg1, Arg2, 1+q, Arg4, Arg5);
    Merge_string(Arg1, Arg2, Arg3, q, Arg4, Arg5);
}//MergeSort_string


void Merge_int(Task* Arg1, int Arg2, int Arg3, int Arg4, int Arg5, bool Arg6)
{
    int n1 = Arg4 - Arg3 + 1; 
    int n2 = Arg5 - Arg4;     

    Task* B = new Task[n1+1];
    Task* C = new Task[n2+1];

    for (int k = 0; k < n1; k++)
    { 
        B[k].id = Arg1[Arg3 + k].id;
        B[k].name = Arg1[Arg3 + k].name;
        B[k].priority = Arg1[Arg3 + k].priority;
        B[k].status = Arg1[Arg3 + k].status; 
        B[k].deadline = Arg1[Arg3 + k].deadline;
        B[k].id_human = Arg1[Arg3 + k].id_human;
        B[k].id_team = Arg1[Arg3 + k].id_team;
        B[k].addiction_id = Arg1[Arg3 + k].addiction_id;
    }

    for (int k = 0; k < n2; k++)
    {

        C[k].id = Arg1[Arg4 + k + 1].id;
        C[k].name = Arg1[Arg4 + k + 1].name;
        C[k].priority = Arg1[Arg4 + k + 1].priority;
        C[k].status = Arg1[Arg4 + k + 1].status; 
        C[k].deadline = Arg1[Arg4 + k + 1].deadline;
        C[k].id_human = Arg1[Arg4 + k + 1].id_human;
        C[k].id_team = Arg1[Arg4 + k + 1].id_team;
        C[k].addiction_id = Arg1[Arg4 + k + 1].addiction_id;
    }

    if(Arg6)
    {
        B[n1].id = INFINITY;
        B[n1].priority = INFINITY;
        B[n1].id_human = INFINITY;
        B[n1].id_team = INFINITY;
        B[n1].addiction_id = INFINITY;
        C[n2].id = INFINITY;
        C[n2].priority = INFINITY;
        C[n2].id_human = INFINITY;
        C[n2].id_team = INFINITY;
        C[n2].addiction_id = INFINITY;
    }// if
    else
    {
        B[n1].id = -INFINITY;
        B[n1].priority = -INFINITY;
        B[n1].id_human = -INFINITY;
        B[n1].id_team = -INFINITY;
        B[n1].addiction_id = -INFINITY;
        C[n2].id = -INFINITY;
        C[n2].priority = -INFINITY;
        C[n2].id_human = -INFINITY;
        C[n2].id_team = -INFINITY;
        C[n2].addiction_id = -INFINITY;
    }//else

    int i = 0;
    int j = 0;

    for (int k = Arg3; k <= Arg5; k++)
    {
        if(Arg6 && getattr_int(B[i], Arg2) <= getattr_int(C[j], Arg2))
        {
            Arg1[k] = B[i];
            i+=1;
        }// if
        else if (Arg6)
        {
            Arg1[k] = C[j];
            j+=1;
        }// else

        if(!Arg6 && getattr_int(B[i], Arg2) >= getattr_int(C[j], Arg2))
        {
            Arg1[k] = B[i];
            i+=1;
        }// if
        else if (!Arg6)
        {
            Arg1[k] = C[j];
            j+=1;
        }// else
    }// for k

    delete[] B;
    delete[] C;
}//Merge_int



void Merge_string(Task* tasks, int field, int left, int middle,
                  int right, bool ascending)
{
    int leftSize = middle - left + 1;
    int rightSize = right - middle;
    Task* first = new Task[leftSize];
    Task* second = new Task[rightSize];

    for (int i = 0; i < leftSize; i++)
    {
        first[i] = tasks[left + i];
    }

    for (int j = 0; j < rightSize; j++)
    {
        second[j] = tasks[middle + 1 + j];
    }

    int i = 0;
    int j = 0;
    int k = left;

    while (i < leftSize && j < rightSize)
    {
        string firstKey = getattr_string(first[i], field);
        string secondKey = getattr_string(second[j], field);

        if ((ascending && firstKey <= secondKey) ||
            (!ascending && firstKey >= secondKey))
        {
            tasks[k++] = first[i++];
        }
        else
        {
            tasks[k++] = second[j++];
        }
    }

    while (i < leftSize)
    {
        tasks[k++] = first[i++];
    }

    while (j < rightSize)
    {
        tasks[k++] = second[j++];
    }

    delete[] first;
    delete[] second;
}



/*
void Merge_string(Task* Arg1, int Arg2, int Arg3, int Arg4, int Arg5, bool Arg6)

{
    int n1 = Arg4 - Arg3 + 1; 
    int n2 = Arg5 - Arg4;     

    Task* B = new Task[n1+1];
    Task* C = new Task[n2+1];

    for (int k = 0; k < n1; k++)
    { 
        B[k].id = Arg1[Arg3 + k].id;
        B[k].name = Arg1[Arg3 + k].name;
        B[k].priority = Arg1[Arg3 + k].priority;
        B[k].status = Arg1[Arg3 + k].status; 
        B[k].deadline = Arg1[Arg3 + k].deadline;
        B[k].id_human = Arg1[Arg3 + k].id_human;
        B[k].id_team = Arg1[Arg3 + k].id_team;
        B[k].addiction_id = Arg1[Arg3 + k].addiction_id;
    }

    for (int k = 0; k < n2; k++)
    {

        C[k].id = Arg1[Arg4 + k + 1].id;
        C[k].name = Arg1[Arg4 + k + 1].name;
        C[k].priority = Arg1[Arg4 + k + 1].priority;
        C[k].status = Arg1[Arg4 + k + 1].status; 
        C[k].deadline = Arg1[Arg4 + k + 1].deadline;
        C[k].id_human = Arg1[Arg4 + k + 1].id_human;
        C[k].id_team = Arg1[Arg4 + k + 1].id_team;
        C[k].addiction_id = Arg1[Arg4 + k + 1].addiction_id;
    }

    if(Arg6)
    {
        B[n1].name = "{";
        B[n1].deadline = "{";
        C[n2].name = "{";
        C[n2].deadline = "{";
        
    }// if
    else
    {
        B[n1].name = "/";
        B[n1].deadline = "/";
        C[n2].name = "/";
        C[n2].deadline = "/";
    }//else

    int i = 0;
    int j = 0;

    for (int k = Arg3; k <= Arg5; k++)
    {
        if(Arg6 && getattr_string(B[i], Arg2) <= getattr_string(C[j], Arg2))
        {
            Arg1[k] = B[i];
            i+=1;
        }// if
        else if (Arg6)
        {
            Arg1[k] = C[j];
            j+=1;
        }// else

        if(!Arg6 && getattr_string(B[i], Arg2) >= getattr_string(C[j], Arg2))
        {
            Arg1[k] = B[i];
            i+=1;
        }// if
        else if (!Arg6)
        {
            Arg1[k] = C[j];
            j+=1;
        }// else
    }// for k

    delete[] B;
    delete[] C;
}//Merge_string
*/