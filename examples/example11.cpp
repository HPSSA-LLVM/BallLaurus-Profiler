#include <iostream>
#include <stdio.h>

int main(){
    int arr[5] = {432, 23, 54, 1, 7};
    int sum = 0;

    for(int i=0; i<2; i++){
        sum += arr[i];
        std::cout << sum << std::endl;
        
        for(int j=0; j<2; j++){
            std::cout << std::endl;
        }
    }

    if(sum > 43){
        sum++;
    }

    return 0;
} 