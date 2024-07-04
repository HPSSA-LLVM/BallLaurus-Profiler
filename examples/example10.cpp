#include <iostream>
#include <stdio.h>

int main(){
    int i;
    std::cin >> i;

    if(i > 0){
      if(i < 50){
        i++;
      }
      else if(i > 100){
        i--;
      }
    }
    else{
        i = i+2;
    }

    return 0;
}    

