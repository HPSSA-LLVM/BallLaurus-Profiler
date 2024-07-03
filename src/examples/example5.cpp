#include <iostream>
#include <stdio.h>

int main(){
    int i;
    std::cin >> i;

    if(i < 0){
        std::cout << "negative";
    }

    std::cout << std::endl;


    return 0;
}