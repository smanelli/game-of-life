#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <signal.h>
#include <time.h>

#define COLUMNS 50
#define ROWS 30
#define MAX_AGE 8
#define HEADER_ROWS 4  // Header + bordi

// Griglia con età delle celle
static unsigned char grid[2][ROWS][COLUMNS];
static int currentGrid = 0;

// Buffer output
#define OUTPUT_BUFFER_SIZE 65536
static char outputBuffer[OUTPUT_BUFFER_SIZE];
static char *bufPtr;

static volatile bool running = true;
static unsigned long aliveCells = 0;

// Timing
static double totalTime = 0.0;
static unsigned long frameCount = 0;

// Flag per primo disegno completo
static bool firstDraw = true;

void handleSigint(int sig) {
    (void)sig;
    running = false;
}

// Colori precompilati
static const char* aliveColors[] = {
    "\x1B[38;2;255;255;100m██",
    "\x1B[38;2;255;200;50m██",
    "\x1B[38;2;255;150;30m██",
    "\x1B[38;2;255;100;50m██",
    "\x1B[38;2;255;50;80m██",
    "\x1B[38;2;220;50;150m██",
    "\x1B[38;2;180;80;220m██",
    "\x1B[38;2;150;100;255m██",
};
static const char deadCell[] = "\x1B[38;2;30;30;40m░░";
static const char resetColor[] = "\x1B[0m";

// Fast string copy
static inline void fastCopy(const char *src) {
    while (*src) *bufPtr++ = *src++;
}

// countNeighbours ottimizzato
static inline int countNeighbours(int g, int row, int col) {
    int rm1 = (row == 0) ? ROWS - 1 : row - 1;
    int rp1 = (row == ROWS - 1) ? 0 : row + 1;
    int cm1 = (col == 0) ? COLUMNS - 1 : col - 1;
    int cp1 = (col == COLUMNS - 1) ? 0 : col + 1;
    
    unsigned char *g0 = grid[g][rm1];
    unsigned char *g1 = grid[g][row];
    unsigned char *g2 = grid[g][rp1];
    
    return (g0[cm1] > 0) + (g0[col] > 0) + (g0[cp1] > 0) +
           (g1[cm1] > 0) +                 (g1[cp1] > 0) +
           (g2[cm1] > 0) + (g2[col] > 0) + (g2[cp1] > 0);
}

void initializeGrid(void) {
    memset(grid, 0, sizeof(grid));
}

void loadRPentomino(int sr, int sc) {
    grid[currentGrid][sr][sc + 1] = 1;
    grid[currentGrid][sr][sc + 2] = 1;
    grid[currentGrid][sr + 1][sc] = 1;
    grid[currentGrid][sr + 1][sc + 1] = 1;
    grid[currentGrid][sr + 2][sc + 1] = 1;
}

void loadGlider(int sr, int sc) {
    grid[currentGrid][sr][sc + 1] = 1;
    grid[currentGrid][sr + 1][sc + 2] = 1;
    grid[currentGrid][sr + 2][sc] = 1;
    grid[currentGrid][sr + 2][sc + 1] = 1;
    grid[currentGrid][sr + 2][sc + 2] = 1;
}

void loadInitialConfiguration(void) {
    loadRPentomino(ROWS / 2 - 2, COLUMNS / 2 - 2);
    loadGlider(3, 3);
    loadGlider(ROWS - 6, COLUMNS - 6);
}

void doLife(void) {
    int nextGrid = 1 - currentGrid;
    unsigned long alive = 0;
    
    unsigned char (*curr)[COLUMNS] = grid[currentGrid];
    unsigned char (*next)[COLUMNS] = grid[nextGrid];
    
    for (int row = 0; row < ROWS; row++) {
        unsigned char *currRow = curr[row];
        unsigned char *nextRow = next[row];
        
        for (int col = 0; col < COLUMNS; col++) {
            int neighbours = countNeighbours(currentGrid, row, col);
            int wasAlive = currRow[col];
            
            if (neighbours == 3 || (neighbours == 2 && wasAlive)) {
                nextRow[col] = (wasAlive < MAX_AGE) ? wasAlive + 1 : MAX_AGE;
                alive++;
            } else {
                nextRow[col] = 0;
            }
        }
    }
    
    aliveCells = alive;
    currentGrid = nextGrid;
}

// Disegno completo (primo frame)
void printLifeFull(unsigned long generation, double avgUs) {
    bufPtr = outputBuffer;
    
    fastCopy("\x1B[H");
    
    char genStr[16], cellStr[16], timeStr[16];
    snprintf(genStr, sizeof(genStr), "%lu", generation);
    snprintf(cellStr, sizeof(cellStr), "%lu", aliveCells);
    snprintf(timeStr, sizeof(timeStr), "%.0fus", avgUs);
    
    fastCopy("\x1B[1;36m╔════════════════════════════════════════════════════════╗\x1B[0m\n");
    bufPtr += sprintf(bufPtr, 
        "\x1B[1;36m║\x1B[0m \x1B[1;33m✦ GAME OF LIFE ✦\x1B[0m │ Gen: \x1B[1;32m%-8s\x1B[0m│ Cells: \x1B[1;35m%-5s\x1B[0m│ \x1B[1;37m%-6s\x1B[0m \x1B[1;36m║\x1B[0m\n",
        genStr, cellStr, timeStr);
    fastCopy("\x1B[1;36m╚════════════════════════════════════════════════════════╝\x1B[0m\n");
    
    unsigned char (*curr)[COLUMNS] = grid[currentGrid];
    
    for (int row = 0; row < ROWS; row++) {
        *bufPtr++ = ' ';
        unsigned char *rowData = curr[row];
        
        for (int col = 0; col < COLUMNS; col++) {
            int age = rowData[col];
            if (age > 0) {
                fastCopy(aliveColors[(age - 1) & 7]);
            } else {
                fastCopy(deadCell);
            }
        }
        fastCopy(resetColor);
        *bufPtr++ = '\n';
    }
    
    fastCopy("\n \x1B[90mYoung ");
    for (int i = 0; i < 4; i++) {
        bufPtr += sprintf(bufPtr, "\x1B[38;2;%d;%d;%dm●", 
            255 - i*20, 255 - i*55, 100 - i*20);
    }
    fastCopy("\x1B[90m → Old ");
    for (int i = 4; i < 8; i++) {
        bufPtr += sprintf(bufPtr, "\x1B[38;2;%d;%d;%dm●", 
            255 - i*15, 50 + i*10, 80 + i*25);
    }
    fastCopy("\x1B[0m  │  \x1B[3;90mCtrl+C to exit\x1B[0m\n");
    
    fwrite(outputBuffer, 1, bufPtr - outputBuffer, stdout);
    fflush(stdout);
}

// DELTA UPDATE: aggiorna solo header e celle cambiate
void printLifeDelta(unsigned long generation, double avgUs) {
    bufPtr = outputBuffer;
    
    // Aggiorna solo l'header (riga 2)
    bufPtr += sprintf(bufPtr, "\x1B[2;1H");  // Vai a riga 2
    
    char genStr[16], cellStr[16], timeStr[16];
    snprintf(genStr, sizeof(genStr), "%lu", generation);
    snprintf(cellStr, sizeof(cellStr), "%lu", aliveCells);
    snprintf(timeStr, sizeof(timeStr), "%.0fus", avgUs);
    
    bufPtr += sprintf(bufPtr, 
        "\x1B[1;36m║\x1B[0m \x1B[1;33m✦ GAME OF LIFE ✦\x1B[0m │ Gen: \x1B[1;32m%-8s\x1B[0m│ Cells: \x1B[1;35m%-5s\x1B[0m│ \x1B[1;37m%-6s\x1B[0m \x1B[1;36m║\x1B[0m",
        genStr, cellStr, timeStr);
    
    // Confronta griglia attuale con precedente e aggiorna solo le celle cambiate
    int prevGrid = 1 - currentGrid;
    unsigned char (*curr)[COLUMNS] = grid[currentGrid];
    unsigned char (*prev)[COLUMNS] = grid[prevGrid];
    
    for (int row = 0; row < ROWS; row++) {
        for (int col = 0; col < COLUMNS; col++) {
            int currAge = curr[row][col];
            int prevAge = prev[row][col];
            
            // Aggiorna solo se cambiato (morte/nascita o cambio età significativo)
            if ((currAge > 0) != (prevAge > 0) || 
                ((currAge > 0) && ((currAge - 1) & 7) != ((prevAge - 1) & 7))) {
                // Posiziona cursore: riga = HEADER_ROWS + row, colonna = 2 + col*2
                bufPtr += sprintf(bufPtr, "\x1B[%d;%dH", HEADER_ROWS + row, 2 + col * 2);
                
                if (currAge > 0) {
                    fastCopy(aliveColors[(currAge - 1) & 7]);
                } else {
                    fastCopy(deadCell);
                }
            }
        }
    }
    
    fastCopy(resetColor);
    
    fwrite(outputBuffer, 1, bufPtr - outputBuffer, stdout);
    fflush(stdout);
}

static inline double getTimeMs(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

int main(void) {
    signal(SIGINT, handleSigint);
    
    unsigned long generation = 0;
    
    initializeGrid();
    loadInitialConfiguration();
    
    printf("\x1B[?25l\x1B[2J");
    fflush(stdout);
    
    double avgUs = 0.0;
    
    // Primo disegno completo
    printLifeFull(generation, avgUs);
    firstDraw = false;
    
    while (running) {
        double startTime = getTimeMs();
        
        doLife();
        generation++;
        
        // Usa delta update dopo il primo frame
        printLifeDelta(generation, avgUs);
        
        double elapsed = (getTimeMs() - startTime) * 1000.0;
        totalTime += elapsed;
        frameCount++;
        avgUs = totalTime / frameCount;
        
        usleep(00000);
    }
    
    printf("\x1B[0m\x1B[?25h\n");
    printf("\x1B[1;33m✦ Terminato dopo %lu generazioni (media: %.1f μs/gen) ✦\x1B[0m\n", 
           generation, avgUs);
    
    return 0;
}
