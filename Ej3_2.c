#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <stdlib.h>

int main() {

    pid_t child = fork();

    if (child < 0) {
        perror("fork");
        return 1;
    }

    if (child == 0) {

        // HIJO
        pid_t grandchild = fork();

        if (grandchild < 0) {
            perror("fork");
            exit(1);
        }

        if (grandchild == 0) {

            // NIETO
            pid_t greatgrandchild = fork();

            if (greatgrandchild < 0) {
                perror("fork");
                exit(1);
            }

            if (greatgrandchild == 0) {

                // BISNIETO
                for (int i = 0; i < 1000000; i++) {
                    printf("Bisnieto: %d\n", i);
                }

                exit(0);

            } else {

                // NIETO
                for (int i = 0; i < 1000000; i++) {
                    printf("Nieto: %d\n", i);
                }

                wait(NULL);
                exit(0);
            }

        } else {

            // HIJO
            for (int i = 0; i < 1000000; i++) {
                printf("Hijo: %d\n", i);
            }

            wait(NULL);
            exit(0);
        }

    } else {

        // PADRE
        wait(NULL);
    }

    return 0;
}
