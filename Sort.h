#pragma once
#include <string>
#include "Task.h"

void SWAP(Task* Arg1, int Arg2, int Arg3);
int type_to_code(int Arg1);
int translate_to_number(std::string Arg1);

//получение поля
int getattr_int(Task &Arg1, int Arg2);
std::string getattr_string(Task &Arg1, int Arg2);

//сортировки

/*************************************************************************************
*                               Q U I C K  S O R T                                   *
*************************************************************************************/

void QuickSort(Task* Arg1, std::string Arg2, int Arg3, bool Arg4);
void QuickSort_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
void QuickSort_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);

int Partition_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
int Partition_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
/*************************************************************************************
*                       I N S E R T I O N  S O R T                                   *
*************************************************************************************/

void InsertionSort(Task* Arg1, std::string Arg2, int Arg3, bool Arg4);
void InsertionSort_int(Task* Arg1, int Arg2, int Arg3, bool Arg4);
void InsertionSort_string(Task* Arg1, int Arg2, int Arg3, bool Arg4);

/*************************************************************************************
*                               M E R G E  S O R T                                   *
*************************************************************************************/

void MergeSort(Task* Arg1, std::string Arg2, int Arg3, bool Arg4);
void MergeSort_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
void MergeSort_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);


void Merge_int(Task* Arg1, int Arg2, int Arg3, int Arg4, int Arg5, bool Arg6);
void Merge_string(Task* Arg1, int Arg2, int Arg3, int Arg4, int Arg5, bool Arg6);

 

void SWAP(Task* Arg1, int Arg2, int Arg3);
int type_to_code(int Arg1);
int translate_to_number(std::string Arg1);

//получение поля
int getattr_int(Task &Arg1, int Arg2);
std::string getattr_string(Task &Arg1, int Arg2);

//сортировки

/*************************************************************************************
*                               Q U I C K  S O R T                                   *
*************************************************************************************/

void QuickSort(Task* Arg1, std::string Arg2, int Arg3, bool Arg4);
void QuickSort_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
void QuickSort_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);

int Partition_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
int Partition_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
/*************************************************************************************
*                       I N S E R T I O N  S O R T                                   *
*************************************************************************************/

void InsertionSort(Task* Arg1, std::string Arg2, int Arg3, bool Arg4);
void InsertionSort_int(Task* Arg1, int Arg2, int Arg3, bool Arg4);
void InsertionSort_string(Task* Arg1, int Arg2, int Arg3, bool Arg4);

/*************************************************************************************
*                               M E R G E  S O R T                                   *
*************************************************************************************/

void MergeSort(Task* Arg1, std::string Arg2, int Arg3, bool Arg4);
void MergeSort_int(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);
void MergeSort_string(Task* Arg1, int Arg2, int Arg3, int Arg4, bool Arg5);


void Merge_int(Task* Arg1, int Arg2, int Arg3, int Arg4, int Arg5, bool Arg6);
void Merge_string(Task* Arg1, int Arg2, int Arg3, int Arg4, int Arg5, bool Arg6);

 