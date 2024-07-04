#include <iostream>
#include <stdio.h>

int main(){
    int i;
    std::cin >> i;

    //std::cout << std::endl;


    switch(i){
      case 0:
      std::cout << "number is zero";
      break;

      case 1:
      std::cout << "number is one";
      break;

      default:
      std::cout << "some other number";
      break;
    }


    return 0;
}