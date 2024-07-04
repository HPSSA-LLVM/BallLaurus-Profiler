#include <iostream>
#include <stdio.h>


int main(){
    int i;
    std::cin >> i;

    if(i < 0){
      std::cout << "negative";
    }

    else if(i>0 && i<10){
      std::cout << "between 0 and 10";
    }

    return 0;
}