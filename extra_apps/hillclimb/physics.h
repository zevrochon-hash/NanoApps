/*
 * physics.h - the car: two wheels on a rigid frame (center, velocity, facing
 * vector and spin), driven by hold-GAS / hold-BRAKE. Fixed-point Q16.
 * Units: px, seconds, radians. y grows down. Spin is positive nose-up.
 */
#ifndef HC_PHYSICS_H
#define HC_PHYSICS_H

#include "fix.h"

#define CAR_WHEEL_R   FX(9)
#define CAR_HALF_AXLE FX(17)         /* half the wheelbase */
#define CAR_INERTIA   FX(578)        /* two point masses at the wheels: 2*(34/2)^2 */
#define CAR_TICK_MS   4              /* one physics step = 4 ms (250 Hz) */

/* tunables (see the tuning program in /tmp during development) */
#define CAR_GRAV      FX(720)
#define CAR_VMAX      FX(290)
#define CAR_VREV      FX(140)
#define CAR_ACCEL     FX(640)
#define CAR_RESP      FX(7)
#define CAR_AIR_ACC   FX(22)
#define CAR_WMAX      FX(10)         /* spin cap, rad/s */
#define CAR_AIR_DELAY FX(0.06)       /* contact must be gone this long before gas/brake spin the car */
#define CAR_GROUND_DAMP FX(9)        /* spin damping while a wheel touches, 1/s */
#define CAR_DRAG      FX(0.25)

enum { TOUCH_REAR = 1, TOUCH_FRONT = 2 };

typedef struct {
    fx x, y;          /* chassis center (axle midpoint) */
    fx vx, vy;        /* velocity */
    fx ux, uy;        /* unit vector rear -> front */
    fx w;             /* spin, rad/s, + = nose up */
    fx air;           /* time since the last wheel contact, seconds */
    uint8_t touch;    /* TOUCH_* bits from the last step */
} Car;

void car_reset(Car *c, fx x, fx y);
void car_step(Car *c, int gas, int brake);     /* one step of CAR_TICK_MS */
void car_rotate(Car *c, fx dth);               /* spin the car in place (tests) */
fx   car_head_x(const Car *c);                 /* driver head, world px */
fx   car_head_y(const Car *c);

#endif /* HC_PHYSICS_H */
