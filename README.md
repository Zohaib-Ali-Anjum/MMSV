# Multithreaded Magic Square Validator (MMSV)

COMP2006 - Operating Systems, Trimester 2 2026
Curtin University Dubai
Student ID: 22852092

## Files

| File                            | Description                                    |
|----------------------------------|------------------------------------------------|
| `mmsv.c`                         | Main C source file                             |
| `Makefile`                       | Build script                                    |
| `valid_3x3.txt`                  | Sample valid 3x3 magic square                   |
| `invalid_3x3.txt`                | Sample invalid 3x3 square (duplicate at 3,3)    |
| `valid_4x4.txt`                  | Sample valid 4x4 magic square (Durer's square)  |
| `invalid_range_3x3.txt`          | Sample invalid square (value out of 1..n^2)     |
| `sample_output_*.txt`            | Captured real output for each input above       |
| `MMSV_Report.docx`               | Assignment report                               |

## How to compile

```
make
```

This runs:
```
gcc -Wall -Wextra -pthread -std=c99 -o mmsv mmsv.c
```

## How to run

```
./mmsv <input_file>
```

Example:
```
./mmsv valid_3x3.txt
./mmsv invalid_3x3.txt
```

You can also run all bundled samples at once:
```
make test
```

## Input file format

Line 1: the size `n`
Next `n` lines: the `n x n` matrix, space-separated

Example (n = 3):
```
3
8 1 6
3 5 7
4 9 2
```

## Program design summary

- The **main thread** reads the input file, spawns 4 worker threads, waits
  for them with `pthread_join`, and prints the final report. It performs
  no validation arithmetic itself.
- **Thread ID-1** validates every row sum against the magic constant.
- **Thread ID-2** validates every column sum against the magic constant.
- **Thread ID-3** validates the main and secondary diagonals.
- **Thread ID-4** validates that 1..n^2 each appear exactly once.
- Each worker only writes to the status fields that belong to its own
  task (rows/cols/diagonals/uniqueness), so those arrays need no lock.
- All four threads write to the single shared `g_score` counter, which
  **is** protected by a mutex (`g_score_mutex`), satisfying the
  "only one thread updates the score at a time" requirement.
- Each worker sleeps 100-500ms (simulating heavy processing) after
  computing its local result but before writing to shared memory, to
  stress-test the synchronization.
- Verified race-free with ThreadSanitizer (`gcc -fsanitize=thread`)
  across multiple repeated runs.

## Clean

```
make clean
```
