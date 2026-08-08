/* ==========================================================================
 * mmsv.c - Multithreaded Magic Square Validator (MMSV)
 *
 * Course : COMP2006 - Operating Systems, Trimester 2, 2026
 * Student: Zohaib (22852092)
 * Campus : Curtin University Dubai
 *
 * Description:
 *   Reads an n x n matrix from a text file and validates whether it is a
 *   valid magic square. Four worker threads run concurrently in addition
 *   to the main thread:
 *
 *     Thread 1 - Row validator          (checks every row sum)
 *     Thread 2 - Column validator       (checks every column sum)
 *     Thread 3 - Diagonal validator     (checks main + secondary diagonal)
 *     Thread 4 - Uniqueness validator   (checks 1..n^2 appear exactly once)
 *
 *   The main thread only reads the file, spawns the workers, waits for
 *   them to finish, and prints the final report. It performs NO
 *   validation arithmetic itself.
 *
 * Compile:
 *   make            (or: gcc -Wall -Wextra -pthread -std=c99 -o mmsv mmsv.c)
 *
 * Run:
 *   ./mmsv <input_file>
 * ==========================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

/* --------------------------------------------------------------------
 * Shared / persistent data structure.
 *
 * Each worker thread only ever writes to the fields that belong to its
 * own task (rows, columns, diagonals, or uniqueness), so there is no
 * race between the workers on this structure itself. The one field
 * that every thread writes to is g_score, which is protected below by
 * g_score_mutex.
 * ------------------------------------------------------------------ */
typedef struct {
    int   n;                     /* size of the square matrix           */
    int **matrix;                /* the n x n grid read from the file   */
    long  magic_constant;        /* target sum every line must equal    */

    int  *row_valid;             /* n entries: 1 = valid, 0 = invalid   */
    int  *col_valid;             /* n entries                           */
    int   diag_main_valid;       /* top-left -> bottom-right diagonal   */
    int   diag_secondary_valid;  /* top-right -> bottom-left diagonal   */
    int   unique_valid;          /* 1 = every value 1..n^2 appears once */
} MagicSquareData;

static MagicSquareData g_data;

/* Global shared score counter and its dedicated mutex. */
static int             g_score = 0;
static pthread_mutex_t g_score_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Dedicated mutex just for console output, so the four
 * "Thread ID-X completed" log lines never interleave/garble on stdout. */
static pthread_mutex_t g_print_mutex = PTHREAD_MUTEX_INITIALIZER;

/* --------------------------------------------------------------------
 * update_score()
 *   Only one thread may modify g_score at a time. The mutex around the
 *   increment/decrement is the critical section requested by the
 *   assignment spec ("only one thread should update the score at a
 *   time").
 * ------------------------------------------------------------------ */
static void update_score(int delta) {
    pthread_mutex_lock(&g_score_mutex);
    g_score += delta;
    pthread_mutex_unlock(&g_score_mutex);
}

/* Thread-safe printing helper used for the completion log lines. */
static void safe_print(const char *msg) {
    pthread_mutex_lock(&g_print_mutex);
    printf("%s\n", msg);
    fflush(stdout);
    pthread_mutex_unlock(&g_print_mutex);
}

/* --------------------------------------------------------------------
 * artificial_delay()
 *   Simulates a heavier workload before a thread commits its results to
 *   shared memory, as required by the spec ("small sleep before
 *   updating shared results to simulate heavy processing and test your
 *   synchronization robustness").
 * ------------------------------------------------------------------ */
static void artificial_delay(void) {
    struct timespec ts;
    ts.tv_sec  = 0;
    ts.tv_nsec = (100 + rand() % 400) * 1000000L; /* 100 - 500 ms */
    nanosleep(&ts, NULL);
}

/* ======================================================================
 * Worker thread functions
 * ==================================================================== */

/* Thread ID-1: validates every row sum against the magic constant. */
void *row_validator(void *arg) {
    (void)arg;
    int n = g_data.n;
    int *local_result = malloc(n * sizeof(int));

    for (int i = 0; i < n; i++) {
        long sum = 0;
        for (int j = 0; j < n; j++) sum += g_data.matrix[i][j];
        local_result[i] = (sum == g_data.magic_constant) ? 1 : 0;
    }

    artificial_delay(); /* simulate heavy processing before writing back */

    for (int i = 0; i < n; i++) {
        g_data.row_valid[i] = local_result[i];
        update_score(local_result[i] ? 1 : -1);
    }

    free(local_result);
    safe_print("Thread ID-1: Row checks completed.");
    return NULL;
}

/* Thread ID-2: validates every column sum against the magic constant. */
void *col_validator(void *arg) {
    (void)arg;
    int n = g_data.n;
    int *local_result = malloc(n * sizeof(int));

    for (int j = 0; j < n; j++) {
        long sum = 0;
        for (int i = 0; i < n; i++) sum += g_data.matrix[i][j];
        local_result[j] = (sum == g_data.magic_constant) ? 1 : 0;
    }

    artificial_delay();

    for (int j = 0; j < n; j++) {
        g_data.col_valid[j] = local_result[j];
        update_score(local_result[j] ? 1 : -1);
    }

    free(local_result);
    safe_print("Thread ID-2: Column checks completed.");
    return NULL;
}

/* Thread ID-3: validates the main and secondary diagonals. */
void *diag_validator(void *arg) {
    (void)arg;
    int n = g_data.n;
    long main_sum = 0, sec_sum = 0;

    for (int i = 0; i < n; i++) {
        main_sum += g_data.matrix[i][i];
        sec_sum  += g_data.matrix[i][n - 1 - i];
    }
    int main_ok = (main_sum == g_data.magic_constant) ? 1 : 0;
    int sec_ok  = (sec_sum  == g_data.magic_constant) ? 1 : 0;

    artificial_delay();

    g_data.diag_main_valid = main_ok;
    update_score(main_ok ? 1 : -1);

    g_data.diag_secondary_valid = sec_ok;
    update_score(sec_ok ? 1 : -1);

    safe_print("Thread ID-3: Diagonal checks completed.");
    return NULL;
}

/* Thread ID-4: validates that 1..n^2 each appear exactly once. */
void *uniqueness_validator(void *arg) {
    (void)arg;
    int n = g_data.n;
    int max_val = n * n;
    int *seen = calloc((size_t)max_val + 1, sizeof(int));
    int duplicate_or_out_of_range = 0;

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            int v = g_data.matrix[i][j];
            if (v < 1 || v > max_val || seen[v]) {
                duplicate_or_out_of_range = 1;
            } else {
                seen[v] = 1;
            }
        }
    }
    free(seen);

    artificial_delay();

    g_data.unique_valid = duplicate_or_out_of_range ? 0 : 1;
    update_score(g_data.unique_valid ? 1 : -1);

    safe_print("Thread ID-4: Uniqueness check completed.");
    return NULL;
}

/* ======================================================================
 * Helper: read the n x n matrix from the input file.
 * Returns 0 on success, -1 on failure.
 * ==================================================================== */
static int load_matrix(const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        perror("fopen");
        return -1;
    }

    int n;
    if (fscanf(fp, "%d", &n) != 1 || n <= 0) {
        fprintf(stderr, "Error: could not read a valid matrix size from '%s'.\n", filename);
        fclose(fp);
        return -1;
    }

    int **matrix = malloc((size_t)n * sizeof(int *));
    for (int i = 0; i < n; i++) {
        matrix[i] = malloc((size_t)n * sizeof(int));
        for (int j = 0; j < n; j++) {
            if (fscanf(fp, "%d", &matrix[i][j]) != 1) {
                fprintf(stderr, "Error: file does not contain a full %dx%d matrix.\n", n, n);
                fclose(fp);
                return -1;
            }
        }
    }
    fclose(fp);

    g_data.n      = n;
    g_data.matrix = matrix;
    g_data.magic_constant = (long)n * ((long)n * n + 1) / 2;

    g_data.row_valid = calloc((size_t)n, sizeof(int));
    g_data.col_valid = calloc((size_t)n, sizeof(int));
    g_data.diag_main_valid      = 0;
    g_data.diag_secondary_valid = 0;
    g_data.unique_valid         = 0;

    return 0;
}

static void free_matrix(void) {
    for (int i = 0; i < g_data.n; i++) free(g_data.matrix[i]);
    free(g_data.matrix);
    free(g_data.row_valid);
    free(g_data.col_valid);
}

/* ======================================================================
 * main() - reads input, spawns workers, waits, prints the final report.
 * Performs no validation arithmetic itself, per the assignment spec.
 * ==================================================================== */
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <input_file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    srand((unsigned int)time(NULL));

    if (load_matrix(argv[1]) != 0) {
        return EXIT_FAILURE;
    }
    int n = g_data.n;

    /* ---- Spawn the four worker threads ---- */
    pthread_t threads[4];
    pthread_create(&threads[0], NULL, row_validator,       NULL);
    pthread_create(&threads[1], NULL, col_validator,       NULL);
    pthread_create(&threads[2], NULL, diag_validator,      NULL);
    pthread_create(&threads[3], NULL, uniqueness_validator, NULL);

    /* ---- Main thread waits for every worker to finish ---- */
    for (int i = 0; i < 4; i++) {
        pthread_join(threads[i], NULL);
    }

    /* ---- Build and print the final validation report ---- */
    printf("\n--- Magic Square Report ---\n");

    int rows_failed = 0, cols_failed = 0;
    for (int i = 0; i < n; i++) if (!g_data.row_valid[i]) rows_failed++;
    for (int j = 0; j < n; j++) if (!g_data.col_valid[j]) cols_failed++;

    /* Rows */
    printf("Rows: ");
    if (rows_failed == 0) {
        printf("All Valid\n");
    } else {
        int first = 1;
        for (int i = 0; i < n; i++) {
            if (!g_data.row_valid[i]) {
                printf("%sRow %d Invalid", first ? "" : ", ", i + 1);
                first = 0;
            }
        }
        printf("\n");
    }

    /* Columns */
    printf("Cols: ");
    if (cols_failed == 0) {
        printf("All Valid\n");
    } else {
        int first = 1;
        for (int j = 0; j < n; j++) {
            if (!g_data.col_valid[j]) {
                printf("%sCol %d Invalid", first ? "" : ", ", j + 1);
                first = 0;
            }
        }
        printf("\n");
    }

    /* Diagonals */
    printf("Diags: ");
    if (g_data.diag_main_valid && g_data.diag_secondary_valid) {
        printf("All Valid\n");
    } else {
        int first = 1;
        if (!g_data.diag_main_valid) {
            printf("Main Diag Invalid");
            first = 0;
        }
        if (!g_data.diag_secondary_valid) {
            printf("%sSecondary Diag Invalid", first ? "" : ", ");
        }
        printf("\n");
    }

    /* Uniqueness */
    printf("Unique: %s\n", g_data.unique_valid ? "Passed" : "Failed (Duplicates found)");

    /* Score summary. Every row, column, diagonal (x2) and the
     * uniqueness check contributes one point, so the maximum
     * achievable score is (2n + 3). */
    int max_score = 2 * n + 3;
    printf("Final Score: %d / %d\n", g_score, max_score);

    int all_valid = (rows_failed == 0) && (cols_failed == 0) &&
                     g_data.diag_main_valid && g_data.diag_secondary_valid &&
                     g_data.unique_valid;

    printf("RESULT: %s\n", all_valid ? "VALID MAGIC SQUARE" : "INVALID MAGIC SQUARE");

    free_matrix();
    return EXIT_SUCCESS;
}
