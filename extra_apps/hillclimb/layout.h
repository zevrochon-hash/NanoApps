/* Hill Climb (fan clone) - screen layout, 240x432. */
#ifndef HC_LAYOUT_H
#define HC_LAYOUT_H

/* camera anchor: the car sits this far from the top-left of the view */
#define CAM_X_PX   72
#define CAM_Y_PX   195
#define TITLE_CAM_X 120          /* parked car screen x on the title screen */
#define TITLE_CAM_Y 330          /* parked car screen y on the title screen */

/* HUD (top panel while playing) */
#define HUD_X 6
#define HUD_Y 6
#define HUD_W 228
#define HUD_H 30

/* pedals: draw rects and the touch zones (whole bottom strip, split at 120) */
#define PED_ZONE_Y 336
#define PED_SPLIT  120
#define PED_Y      340
#define PED_W      104
#define PED_H      82
#define BRAKE_X    10
#define GAS_X      126

/* title screen */
#define LOGO_Y     50
#define SUB_Y      82
#define CARD_X     42
#define CARD_Y     98
#define CARD_W     156
#define CARD_H     46
#define START_X    40
#define START_Y    158
#define START_W    160
#define START_H    42
#define HINT1_Y    212
#define HINT2_Y    224
#define HINT3_Y    236
#define FOOT_Y     414

/* game over card */
#define OVER_X     20
#define OVER_Y     96
#define OVER_W     200
#define OVER_H     226
#define RETRY_X    60
#define RETRY_Y    254
#define RETRY_W    120
#define RETRY_H    36

#define START_X_PX     48            /* car start x: clear of the coin at x=32 */
#define RETRY_WAIT_MS 600u       /* ignore taps right after a run ends */

#endif /* HC_LAYOUT_H */
