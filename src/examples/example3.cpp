#include <iostream>
#include <stdio.h>



int main() {
  int arr[4] = {423, 12, 43, 32};
  int i;
  std::cin >> i;

  if(i>=0 && i<2){
    std::cout << arr[i] << std::endl;
    std::cout << arr[i+1] << std::endl;
    std::cout << arr[i+2] << std::endl;
  }
  
  return 0;
}