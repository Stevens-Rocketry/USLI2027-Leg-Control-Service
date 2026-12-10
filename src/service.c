/*
 *    George K Oliynyk
 *    Stevens Rocketry USLI 2027
 *
 *    This file contains the definitions actually filled in for when a service
 *    is built. For the most part, if you are making a new service, you should
 *    not touch any of the other provided files unless you know what you are
 *    doing. Which hopefully you do.
 */

#include "service.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <imu.h>
#include <string.h>

#include "PID.h"

#define KP 0
#define KI 0
#define KD 0

#define TAU 0.02f

#define INTG_MIN (-50)
#define INTG_MAX 50

PIDController XAxisPID;
PIDController YAxisPID;

struct imu* IMU;

_Static_assert(INTG_MIN < 100 && INTG_MIN > -100, "Integrator minimum out of bounds!");
_Static_assert(INTG_MAX < 100 && INTG_MAX > -100, "Integrator maximum out of bounds!");
_Static_assert(INTG_MIN < INTG_MAX, "Integrator minimum exceeds integrator maximum!");

void init_PID(PIDController *pid, float initial_measurement) {
  PIDController_Init(pid);

  pid->Kp = KP;
  pid->Ki = KI;
  pid->Kd = KD;

  pid->tau = TAU;

  pid->limMin = -100.0f;
  pid->limMax = 100.0f;

  pid->limMinInt = INTG_MIN;
  pid->limMaxInt = INTG_MAX;

  pid->prevMeasurement = initial_measurement;
}

int service_startup(uint64_t watchdog_interval) {
  int timeout_ms = (int)(watchdog_interval / 1000);
  IMU = imu_open(timeout_ms);

  if (!IMU) {
    fprintf(stderr, "Failed to acquire IMU!");
    return -errno;
  }

  int r;
  struct imu_sample sample[1];

  r = imu_read(IMU, sample, 1, timeout_ms);
  if (r < 0) {
    fprintf(stderr, "Failed to get IMU samples: %s", strerror(errno));
    return -errno;
  }
  if (!r) {
    fprintf(stderr, "No IMU samples returned: %s", strerror(errno));
    return -errno;
  }

  init_PID(&XAxisPID, sample[0].x);
  init_PID(&YAxisPID, sample[0].y);
  return EXIT_SUCCESS;
}

int service_shutdown() {
  imu_close(IMU);
  return EXIT_SUCCESS;
}

int service_reload() {
  /* FILL IN */
  return EXIT_SUCCESS;
}

int service_oneshot() {
  /* FILL IN */
  return EXIT_SUCCESS;
}

int service_loop() {
  /* FILL IN */
  return EXIT_SUCCESS;
}


