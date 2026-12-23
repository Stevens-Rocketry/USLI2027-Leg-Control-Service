/*
 *    George K Oliynyk
 *    Stevens Rocketry USLI 2027
 */

#ifndef LEG_H
#define LEG_H

#define LEG_COUNT 3

#include <pwm.h>

enum legdirection {
  LEG_NORMAL = 1,
  LEG_INVERSE = -1
};

typedef struct leg {
    const u_int8_t ID;
    const double offset;
    const enum legdirection direction;
    const u_int8_t forwardChannel;
    const u_int8_t backChannel;
    float pwm;
    struct pwm* forwardPWM;
    struct pwm* backPWM;
} leg_t;

const leg_t forwardleg = {
    .ID = 0,
    .offset = 0,
    .direction = LEG_NORMAL,
    .pwm = 0,
    .forwardChannel = 0,
    .backChannel = 1
};

const leg_t backrightleg = {
    .ID = 1,
    .offset = 2.094,
    .direction = LEG_NORMAL,
    .pwm = 0,
    .forwardChannel = 2,
    .backChannel = 3
};

const leg_t backleftleg = {
    .ID = 2,
    .offset = 2.094 * 2,
    .direction = LEG_NORMAL,
    .pwm = 0,
    .forwardChannel = 4,
    .backChannel = 5
};

leg_t Legs[LEG_COUNT] = {forwardleg, backrightleg, backleftleg};

#endif //LEG_H
