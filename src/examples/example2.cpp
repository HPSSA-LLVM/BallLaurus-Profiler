#include <iostream>
#include <stdio.h>

int f(int a, int b){
    if(a > b) return a;
    return b;
}

int main() {
  int a = 9838, b = 88373;

  std::cout << f(a,b)<< std::endl;
  std::cout << f(b,a)<< std::endl;
  return 0;
}

