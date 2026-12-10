/*
 *    George K Oliynyk
 *    Stevens Rocketry USLI 2027
 */

#ifndef LEG_H
#define LEG_H

enum legdirection {
  LEG_NORMAL = 1,
  LEG_INVERSE = -1
};

typedef struct leg {
  float offset;
  enum legdirection direction;
} leg_t;

const leg_t forwardleg = {
    .offset = 0,
    .direction = LEG_NORMAL
};

const leg_t backrightleg = {
     .offset = 2.094,
     .direction = LEG_NORMAL
};

const leg_t backleftleg = {
     .offset = 2.094 * 2,
     .direction = LEG_NORMAL
};

leg_t Legs[3] = {forwardleg, backrightleg, backleftleg};

#endif //LEG_H
