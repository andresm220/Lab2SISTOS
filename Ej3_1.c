#include <stdio.h>

int main() {

    for (int i = 0; i < 1000000; i++) {
        printf("Loop1: %d\n", i);
    }

    for (int i = 0; i < 1000000; i++) {
        printf("Loop2: %d\n", i);
    }

    for (int i = 0; i < 1000000; i++) {
        printf("Loop3: %d\n", i);
    }

    return 0;
}




