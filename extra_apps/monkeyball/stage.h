#ifndef MB_STAGE_H
#define MB_STAGE_H

#include <stdint.h>

#define STAGE_COUNT 5
#define STAGE_COLS  9

typedef struct {
    const char *name;
    int rows;
    const char *const *map;      /* rows from near (0) to far (rows - 1) */
} MbStage;

const MbStage *stage_get(int idx);

/* Cell at (gx, gy). Map legend: '#' floor, 'S' start, 'B' banana on floor,
   'G' goal floor, 'P' bumper pillar on floor, '.' empty (sky). Outside the
   map: '.' */
char stage_cell(const MbStage *s, int gx, int gy);

/* World x of the center of column gx (map columns are centered on x = 0). */
float stage_cx(const MbStage *s, int gx);

/* 1 when the cell carries the ball (floor, start, banana, goal, pillar). */
int stage_floor(char ch);

/* Map column and row under a world position. */
int stage_col(float wx);
int stage_row(float wy);

#endif /* MB_STAGE_H */
