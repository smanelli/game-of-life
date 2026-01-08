# Conway's Game of Life

A high-performance terminal-based Game of Life implementation in C.

## Features
- 🎨 True color (24-bit) visualization with age-based gradients
- ⚡ Delta update rendering (~7μs per generation)
- 🔄 Toroidal grid (edges wrap around)
- 📊 Real-time statistics (generation, cells, timing)

## Build
```bash
gcc -O3 -o life life.c
```

## Run
```bash
./life
```

Press Ctrl+C to exit.

## Performance Optimizations
- Loop unrolling for neighbor counting
- Direct pointer access
- Delta rendering (only changed cells are updated)
