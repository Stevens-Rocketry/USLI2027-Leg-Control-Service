/*
 *    George K Oliynyk
 *    Stevens Rocketry USLI 2027
 */

#ifndef LEG_H
#define LEG_H

#define LEG_COUNT 3

enum legdirection {
  LEG_NORMAL = 1,
  LEG_INVERSE = -1
};

typedef struct leg {
    const u_int8_t ID;
    const double offset;
    const enum legdirection direction;
    float pwm;
} leg_t;

const leg_t forwardleg = {
    .ID = 0,
    .offset = 0,
    .direction = LEG_NORMAL,
    .pwm = 0
};

const leg_t backrightleg = {
    .ID = 1,
    .offset = 2.094,
    .direction = LEG_NORMAL,
    .pwm = 0
};

const leg_t backleftleg = {
    .ID = 2,
    .offset = 2.094 * 2,
    .direction = LEG_NORMAL,
    .pwm = 0
};

leg_t Legs[LEG_COUNT] = {forwardleg, backrightleg, backleftleg};

#endif //LEG_H
