#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>

int main() {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        // HIJO: conteo (tarda varios segundos por el printf)
        for (int i = 1; i <= 4000000; i++) {
            printf("%d\n", i);
        }
    } else {
        // PADRE: ciclo infinito
        while (1) { }
    }

    return 0;
}
