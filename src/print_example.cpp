#include <iostream>
#include <stdio.h>

void print_array(int *count, int N)
{
    for (int j = 0; j < N; j++)
    {
        std::cout << "j:" << count[j] << "\n";
    }
}

int main()
{
    int count[2] = {0, 0};
    print_array(count, 2);
}