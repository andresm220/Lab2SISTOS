#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <stdlib.h>

int main(void) {
    clock_t start, end;

    start = clock();  // justo antes del primer fork (como pide el enunciado)

    pid_t child = fork();
    if (child < 0) {
        perror("fork child");
        return 1;
    }

    volatile int sink = 0;

    if (child == 0) {
        // ---- PROCESO HIJO ----
        pid_t grandchild = fork();
        if (grandchild < 0) {
            perror("fork grandchild");
            exit(1);
        }

        if (grandchild == 0) {
            // ---- PROCESO NIETO ----
            pid_t greatgrandchild = fork();
            if (greatgrandchild < 0) {
                perror("fork greatgrandchild");
                exit(1);
            }

            if (greatgrandchild == 0) {
                // ---- PROCESO BISNIETO ----
                for (int i = 0; i < 1000000; i++) { sink += i; }
                exit(0);
            } else {
                // ---- NIETO (exclusivo): hace su for y espera al bisnieto ----
                for (int i = 0; i < 1000000; i++) { sink += i; }
                waitpid(greatgrandchild, NULL, 0);
                exit(0);
            }

        } else {
            // ---- HIJO (exclusivo): hace su for y espera al nieto ----
            for (int i = 0; i < 1000000; i++) { sink += i; }
            waitpid(grandchild, NULL, 0);
            exit(0);
        }

    } else {
        // ---- PROCESO PADRE/RAÍZ (exclusivo) ----
        waitpid(child, NULL, 0);
        end = clock();  // justo después de que termine el hijo (como pide el enunciado)

        double diff_ticks = (double)(end - start);
        printf("Ticks: %f\n", diff_ticks);

        double diff_sec = diff_ticks / CLOCKS_PER_SEC;
        printf("CPU seconds: %f\n", diff_sec);
    }

    return 0;
}
