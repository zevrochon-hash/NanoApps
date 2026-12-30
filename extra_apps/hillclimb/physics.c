/*
 * physics.c - arcade car physics for Hill Climb.
 *
 * The car is a rigid frame with a wheel at each end. Each step:
 *   1. gravity, drag, spin and position integrate;
 *   2. each wheel that is below the ground is pushed back out, gets a normal
 *      impulse (which also spins the frame), and a drive impulse along the
 *      ground (rear wheel first; front wheel only when the rear is in the air);
 *   3. in the air, holding GAS spins nose-up and BRAKE spins nose-down, so
 *      the player can flip the car, like the original game.
 * No floating point and no trigonometry: the facing vector is rotated by a
 * small-angle step and kept at unit length.
 */
#include "physics.h"
#include "terrain.h"

#define DT_FX   ((fx)262)                      /* CAR_TICK_MS / 1000 s in Q16 (262/65536) */
#define STEP(v) ((fx)(((int64_t)(v) * DT_FX) >> 16))  /* a per-second value, once per step */

static const fx DRIVE_CAP    = STEP(CAR_ACCEL);
static const fx RESP_STEP    = STEP(CAR_RESP);
static const fx GRAV_STEP    = STEP(CAR_GRAV);
static const fx AIR_ACC_STEP = STEP(CAR_AIR_ACC);
static const fx DAMP_STEP    = STEP(CAR_GROUND_DAMP);
static const fx DRAG_K       = FX_ONE - STEP(CAR_DRAG);

void car_reset(Car *c, fx x, fx y)
{
    c->x = x;
    c->y = y;
    c->vx = c->vy = 0;
    c->ux = FX_ONE;
    c->uy = 0;
    c->w = 0;
    c->air = 0;
    c->touch = TOUCH_REAR | TOUCH_FRONT;
}

void car_rotate(Car *c, fx dth)
{
    /* small-angle step, then one Newton step back to unit length:
       for |u| close to 1, 1/|u| is about (3 - |u|^2) / 2 */
    fx nx = c->ux + fmul(dth, c->uy);
    fx ny = c->uy - fmul(dth, c->ux);
    fx k = FX_ONE - fmul(dth, dth) / 2;
    nx = fmul(nx, k);
    ny = fmul(ny, k);
    fx n = (3 * FX_ONE - (fmul(nx, nx) + fmul(ny, ny))) >> 1;
    c->ux = fmul(nx, n);
    c->uy = fmul(ny, n);
}

fx car_head_x(const Car *c)
{
    /* 20 px above the axle line (along the roof normal), 4 px toward the front */
    return c->x + fmul(c->uy, FX(20)) + fmul(c->ux, FX(4));
}

fx car_head_y(const Car *c)
{
    return c->y - fmul(c->ux, FX(20)) + fmul(c->uy, FX(4));
}

/* Resolve one wheel at offset (+H,0) for front (s=+1) or (-H,0) for rear.
 * Returns 1 when the wheel touched the ground. */
static int wheel_contact(Car *c, int s, int gas, int brake, int drive)
{
    fx rx = s > 0 ? fmul(c->ux, CAR_HALF_AXLE) : -fmul(c->ux, CAR_HALF_AXLE);
    fx ry = s > 0 ? fmul(c->uy, CAR_HALF_AXLE) : -fmul(c->uy, CAR_HALF_AXLE);
    fx px = c->x + rx;
    fx py = c->y + ry;
    fx h = terrain_height(px);
    fx pen = py + CAR_WHEEL_R - h;
    if (pen <= 0) return 0;

    /* push out: half straight up, half by tilting the frame about the center */
    fx lift = pen >> 1;
    c->y -= lift;
    car_rotate(c, s > 0 ? fdiv(lift, CAR_HALF_AXLE) : -fdiv(lift, CAR_HALF_AXLE));

    /* recompute the wheel offset after the tilt */
    rx = s > 0 ? fmul(c->ux, CAR_HALF_AXLE) : -fmul(c->ux, CAR_HALF_AXLE);
    ry = s > 0 ? fmul(c->uy, CAR_HALF_AXLE) : -fmul(c->uy, CAR_HALF_AXLE);

    /* ground normal: n = (slope, -1) / len, pointing up/out of the ground */
    fx sl = terrain_slope(px);
    fx inv = fdiv(FX_ONE, fx_sqrt(FX_ONE + fmul(sl, sl)));
    fx nx = fmul(sl, inv);
    fx ny = -inv;

    /* velocity of the wheel center */
    fx vpx = c->vx + fmul(c->w, ry);
    fx vpy = c->vy - fmul(c->w, rx);
    fx vn = fmul(vpx, nx) + fmul(vpy, ny);
    if (vn < 0) {
        /* normal impulse at the wheel: removes the inward velocity and
           transfers the right share into spin (nose-up torque is positive) */
        fx tr = fmul(nx, ry) - fmul(ny, rx);           /* torque arm of the normal */
        fx k = FX_ONE + fdiv(fmul(tr, tr), CAR_INERTIA);
        fx j = fdiv(-vn, k);
        fx jx = fmul(j, nx), jy = fmul(j, ny);
        c->vx += jx;
        c->vy += jy;
        c->w += fdiv(fmul(jx, ry) - fmul(jy, rx), CAR_INERTIA);
    }

    if (drive && (gas || brake)) {
        /* drive pushes the frame along the ground without a torque of its
           own: the car follows the hills and the throttle cannot flip it */
        fx tx = inv, ty = fmul(sl, inv);               /* unit tangent, +x direction */
        fx vcx = c->vx + fmul(c->w, ry);
        fx vcy = c->vy - fmul(c->w, rx);
        fx vt = fmul(vcx, tx) + fmul(vcy, ty);
        fx target = gas ? CAR_VMAX : -CAR_VREV;
        fx dv = fmul(target - vt, RESP_STEP);
        if (dv > DRIVE_CAP) dv = DRIVE_CAP;
        if (dv < -DRIVE_CAP) dv = -DRIVE_CAP;
        c->vx += fmul(dv, tx);
        c->vy += fmul(dv, ty);
    }
    return 1;
}

void car_step(Car *c, int gas, int brake)
{
    /* 1. integrate */
    c->vy += GRAV_STEP;
    if (!c->touch) {
        c->air += DT_FX;
        /* only a real jump lets GAS / BRAKE spin the car; tiny bounces do not */
        if (c->air > CAR_AIR_DELAY) {
            if (gas) c->w += AIR_ACC_STEP;
            if (brake) c->w -= AIR_ACC_STEP;
        }
    } else {
        c->air = 0;
        c->w = fmul(c->w, FX_ONE - DAMP_STEP);
    }
    if (c->w > CAR_WMAX) c->w = CAR_WMAX;
    if (c->w < -CAR_WMAX) c->w = -CAR_WMAX;
    c->vx = fmul(c->vx, DRAG_K);
    c->vy = fmul(c->vy, DRAG_K);
    car_rotate(c, fmul(c->w, DT_FX));
    c->x += fmul(c->vx, DT_FX);
    c->y += fmul(c->vy, DT_FX);

    /* 2. contacts: rear drives; front drives only when the rear is off the ground */
    uint8_t touch = 0;
    int rear = wheel_contact(c, -1, gas, brake, 1);
    if (rear) touch |= TOUCH_REAR;
    int front = wheel_contact(c, +1, gas, brake, rear ? 0 : 1);
    if (front) touch |= TOUCH_FRONT;

    /* a second pass settles the case where both wheels push on the same step */
    if (rear && front) {
        wheel_contact(c, -1, gas, brake, 0);
        wheel_contact(c, +1, gas, brake, 0);
    }
    c->touch = touch;
}
