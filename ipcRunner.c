#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// Runner: solo 1 fork(), y en cada rama execl a ipc con distinto x.
int main(int argc, char *argv[]) {
    int n = 5;
    if (argc == 2) {
        n = atoi(argv[1]);
        if (n <= 0) {
            fprintf(stderr, "Uso: %s [n]\n", argv[0]);
            return 1;
        }
    }

    char nbuf[32];
    snprintf(nbuf, sizeof(nbuf), "%d", n);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        // Hijo -> ejecuta ipc con 'a'
        execl("./ipc", "./ipc", nbuf, "a", (char*)NULL);
        perror("execl ipc a");
        _exit(1);
    } else {
        // Padre -> ejecuta ipc con 'b'
        execl("./ipc", "./ipc", nbuf, "b", (char*)NULL);
        perror("execl ipc b");
        return 1;
    }
}
