#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <string.h>
#include <errno.h>
#include <sys/wait.h>

// =================== Config ===================
#define SHM_NAME   "/lab2_ipc_shm"
#define SHM_SIZE   4096

// Para comunicación ENTRE instancias (pipes nombrados).
// Usamos dos FIFOs (bidireccional) para evitar bloqueos.
#define FIFO_A2B   "/tmp/lab2_ipc_a2b"
#define FIFO_B2A   "/tmp/lab2_ipc_b2a"

// =================== Shared memory layout ===================
// Guardamos un cursor compartido (write_pos) + el arreglo de chars.
// write_pos permite que ambas instancias sepan hasta dónde se ha escrito
// sin pisarse (usamos una operación atómica).
typedef struct {
    size_t write_pos;
    char data[SHM_SIZE - sizeof(size_t)];
} shm_layout_t;

// =================== Helpers ===================
static void die(const char *msg) {
    perror(msg);
    exit(1);
}

static void ensure_fifo(const char *path) {
    if (mkfifo(path, 0666) < 0) {
        if (errno != EEXIST) die("mkfifo");
    }
}

// Abrir FIFO para escribir puede fallar si aún no hay lector.
// Reintentamos con pausa corta.
static int open_fifo_w_retry(const char *path) {
    for (;;) {
        int fd = open(path, O_WRONLY | O_NONBLOCK);
        if (fd >= 0) return fd;
        if (errno != ENXIO && errno != ENOENT) die("open fifo write");
        usleep(100000); // 0.1s
    }
}

static int open_fifo_r_nonblock(const char *path) {
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) die("open fifo read");
    return fd;
}

// Lee "pid fd\n" desde FIFO (espera activa hasta tener algo válido).
static void read_pid_fd(int fd, int self_pid, int *other_pid, int *other_fd) {
    char buf[128];
    for (;;) {
        ssize_t r = read(fd, buf, sizeof(buf) - 1);
        if (r < 0) {
            if (errno == EAGAIN) { usleep(100000); continue; }
            die("read fifo");
        }
        if (r == 0) { usleep(100000); continue; }

        buf[r] = '\0';

        int pidtmp, fdtmp;
        if (sscanf(buf, "%d %d", &pidtmp, &fdtmp) == 2) {
            if (pidtmp != self_pid) {
                *other_pid = pidtmp;
                *other_fd = fdtmp;
                return;
            }
        }

        // Si fue fragmento o mi propio mensaje, seguimos intentando.
        usleep(100000);
    }
}

int main(int argc, char *argv[]) {
    // ========== Args ==========
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <n> <x>\n", argv[0]);
        return 1;
    }

    int n = atoi(argv[1]);
    char x = argv[2][0];

    if (n <= 0) {
        fprintf(stderr, "Error: n debe ser > 0\n");
        return 1;
    }

    // ========== 1) FIFOs (pipes nombrados) ==========
    ensure_fifo(FIFO_A2B);
    ensure_fifo(FIFO_B2A);

    // ========== 2) shm_open: crear o adherirse ==========
    int created = 0;
    int shm_fd = shm_open(SHM_NAME, O_RDWR | O_CREAT | O_EXCL, 0666);
    if (shm_fd >= 0) {
        created = 1;
        if (ftruncate(shm_fd, SHM_SIZE) < 0) die("ftruncate");
        printf("%c: Created new shared mem obj\n", x);
    } else {
        // Detectar si ya existe usando errno (EEXIST)
        if (errno != EEXIST) die("shm_open create");
        shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
        if (shm_fd < 0) die("shm_open existing");
        printf("%c: Shared mem obj already created\n", x);
    }

    // ========== 3) Enviar/recibir "fd" entre instancias por FIFO ==========
    // IMPORTANTE:
    // - El número de FD recibido NO debe usarse para mmap.
    // - Solo lo desplegamos para cumplir el requerimiento del enunciado.
    //
    // Rol: el que creó la shm es "A" (created=1), el otro es "B".
    const char *fifo_out_path = created ? FIFO_A2B : FIFO_B2A;
    const char *fifo_in_path  = created ? FIFO_B2A : FIFO_A2B;

    int fifo_in  = open_fifo_r_nonblock(fifo_in_path);
    int fifo_out = open_fifo_w_retry(fifo_out_path);

    int self_pid = (int)getpid();

    char line[64];
    int len = snprintf(line, sizeof(line), "%d %d\n", self_pid, shm_fd);
    if (write(fifo_out, line, len) < 0) die("write fifo");

    int other_pid = -1, other_fd = -1;
    read_pid_fd(fifo_in, self_pid, &other_pid, &other_fd);

    printf("%c: My shm fd: %d\n", x, shm_fd);
    printf("%c: Received shm fd (from PID %d): %d\n", x, other_pid, other_fd);
    printf("%c: NOTE: Not using received fd for mmap (as required)\n", x);

    // ========== 4) mmap usando MI shm_fd (NO el recibido) ==========
    shm_layout_t *shm = mmap(NULL, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm == MAP_FAILED) die("mmap");

    // Inicializa solo el que creó la shm
    if (created) {
        shm->write_pos = 0;
        memset(shm->data, 0, sizeof(shm->data));
    }

    // Pequeña pausa para que ambas instancias alcancen a mapear y escribir (evita que una termine demasiado antes)
    usleep(200000); // 0.2s

    // ========== 5) fork + pipe ordinario (padre -> hijo) ==========
    int pfd[2];
    if (pipe(pfd) < 0) die("pipe");

    pid_t pid = fork();
    if (pid < 0) die("fork");

    if (pid == 0) {
        // ========== HIJO ==========
        close(pfd[1]); // no escribe

        char c;
        while (read(pfd[0], &c, 1) == 1) {
            // Reservar posición compartida sin pisarse (atómico)
            size_t pos = __sync_fetch_and_add(&shm->write_pos, 1);
            if (pos < sizeof(shm->data)) {
                shm->data[pos] = c;
            }
        }

        close(pfd[0]);
        munmap(shm, SHM_SIZE);
        close(shm_fd);
        close(fifo_in);
        close(fifo_out);
        _exit(0);

    } else {
        // ========== PADRE ==========
        close(pfd[0]); // no lee

        // Ciclo con # iteraciones igual al tamaño asignado a la memoria compartida (data)
        int limit = (int)sizeof(shm->data);
        for (int i = 0; i < limit; i++) {
            if (i % n == 0) {
                if (write(pfd[1], &x, 1) < 0) die("write pipe");
            }
        }

        close(pfd[1]);          // EOF para el hijo
        waitpid(pid, NULL, 0);  // esperar al hijo mientras escribe

        // Otra pequeña pausa para que la otra instancia también alcance a escribir antes de imprimir
        usleep(200000); // 0.2s

        // Mostrar contenido de memoria compartida (hasta write_pos)
        size_t w = shm->write_pos;
        if (w > sizeof(shm->data)) w = sizeof(shm->data);

        printf("%c: Shared memory has: ", x);
        for (size_t i = 0; i < w; i++) {
            char ch = shm->data[i];
            if (ch == 0) ch = '.'; // por si hay huecos
            putchar(ch);
        }
        putchar('\n');

        // Limpieza defensiva
        munmap(shm, SHM_SIZE);
        close(shm_fd);
        close(fifo_in);
        close(fifo_out);

        // NO hacemos shm_unlink aquí para no romper a la otra instancia si aún la usa.
        // Limpieza manual (cuando termines de probar):
        //   rm -f /tmp/lab2_ipc_a2b /tmp/lab2_ipc_b2a
        //   rm -f /dev/shm/lab2_ipc_shm
        return 0;
    }
}
