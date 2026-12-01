/* Keeps the processors busy at ordinary priority. Usage: load SECONDS */
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>

#define THREADS 8

static void *spin(void *unused)
{
    (void)unused;
    for (volatile unsigned long n = 0;; n++) {
        /* busy work */
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    unsigned seconds = (argc > 1) ? (unsigned)atoi(argv[1]) : 20;
    for (int i = 0; i < THREADS; i++) {
        pthread_t thread;
        if (pthread_create(&thread, NULL, spin, NULL) != 0) {
            return EXIT_FAILURE;
        }
    }
    sleep(seconds);
    return EXIT_SUCCESS;  /* leaving main stops the busy threads */
}
