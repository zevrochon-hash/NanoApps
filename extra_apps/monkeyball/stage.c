/*
 * stage.c - Super Monkey Ball (fan clone): the five original stages.
 * Each row string is STAGE_COLS characters; row 0 is the near (start) end,
 * higher rows are farther away (the ball rolls toward +y).
 */
#include "stage.h"

static const char *const S1[] = {
    ".#######.",
    ".###S###.",
    ".###B###.",
    ".###B###.",
    ".###B###.",
    ".###B###.",
    ".###B###.",
    ".##...##.",
    ".###B###.",
    ".###B###.",
    ".###G###.",
};

static const char *const S2[] = {
    "..#####..",
    "..##S##..",
    "..#####..",
    "....B....",
    "....#....",
    "....B....",
    "....#....",
    "....B....",
    "....#....",
    "..#####..",
    "..##G##..",
    "..#####..",
};

static const char *const S3[] = {
    ".#######.",
    ".###S###.",
    ".#######.",
    "..#...#..",
    "..B...B..",
    "..#...#..",
    ".#######.",
    ".###B###.",
    ".###B###.",
    ".###G###.",
    ".#######.",
};

static const char *const S4[] = {
    ".#######.",
    ".###S###.",
    ".#######.",
    ".##P#P##.",
    ".#######.",
    ".#P###P#.",
    ".#######.",
    ".###B###.",
    ".###B###.",
    ".##P#P##.",
    ".#######.",
    ".###B###.",
    ".###G###.",
    ".#######.",
};

static const char *const S5[] = {
    "..#####..",
    "..##S##..",
    "....#....",
    "..#####..",
    "..##B##..",
    ".....#...",
    "..#####..",
    "..##B##..",
    "...#.....",
    "..#####..",
    "..##B##..",
    ".....#...",
    "..#####..",
    "..##B##..",
    "....#....",
    "..#####..",
    "..##G##..",
};

static const MbStage STAGES[STAGE_COUNT] = {
    { "FIRST ROLL",    11, S1 },
    { "NARROW BRIDGE", 12, S2 },
    { "SPLIT PATH",    11, S3 },
    { "BUMPER ALLEY",  14, S4 },
    { "ISLAND HOP",    17, S5 },
};

const MbStage *stage_get(int idx)
{
    if (idx < 0) idx = 0;
    if (idx >= STAGE_COUNT) idx = STAGE_COUNT - 1;
    return &STAGES[idx];
}

char stage_cell(const MbStage *s, int gx, int gy)
{
    if (!s || gx < 0 || gx >= STAGE_COLS || gy < 0 || gy >= s->rows) return '.';
    return s->map[gy][gx];
}

float stage_cx(const MbStage *s, int gx)
{
    (void)s;
    return (float)gx - (float)(STAGE_COLS - 1) * 0.5f;
}

int stage_floor(char ch)
{
    return ch == '#' || ch == 'S' || ch == 'G' || ch == 'B' || ch == 'P';
}

static int ifloor(float v)
{
    int i = (int)v;
    if ((float)i > v) i--;
    return i;
}

int stage_col(float wx)
{
    return ifloor(wx + (float)(STAGE_COLS - 1) * 0.5f + 0.5f);
}

int stage_row(float wy)
{
    return ifloor(wy + 0.5f);
}
