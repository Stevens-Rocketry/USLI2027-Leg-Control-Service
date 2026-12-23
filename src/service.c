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
#include <math.h>

#include "PID.h"
#include "leg.h"

#define KP 100
#define KI 10
#define KD 0

#define TAU 0.02f

#define INTG_MIN (-50)
#define INTG_MAX 50

#define SAMPLE_COUNT 8

static int timeout_ms;
static int64_t prev_ts;

static PIDController XAxisPID;
static PIDController YAxisPID;

static struct imu* IMU;

_Static_assert(INTG_MIN < 100 && INTG_MIN > -100, "Integrator minimum out of bounds!");
_Static_assert(INTG_MAX < 100 && INTG_MAX > -100, "Integrator maximum out of bounds!");
_Static_assert(INTG_MIN < INTG_MAX, "Integrator minimum exceeds integrator maximum!");

/* HELPERS */

void init_PID(PIDController *pid, float initial_measurement) {
  PIDController_Init(pid);

  pid->Kp = KP;
  pid->Ki = KI;
  pid->Kd = KD;

  pid->tau = TAU;

  pid->limMin = -100.0f;
  pid->limMax = 100.0f;

  pid->limMinInt = (float)INTG_MIN;
  pid->limMaxInt = (float)INTG_MAX;

  pid->prevMeasurement = initial_measurement;
}

int get_median_sample(struct imu_sample *sample) {
  int r = 0, samples_read;
  struct imu_sample samples[SAMPLE_COUNT] = {0};

  samples_read = imu_read_fresh(IMU, samples, SAMPLE_COUNT, timeout_ms, IMU_ACCEL);

  if (samples_read <= 0) {
    return samples_read;
  }

  r = imu_median(samples, samples_read, sample);
  if (r == -1) {
    return r;
  }

  return samples_read;
}

int set_leg_pwm(leg_t leg) {
  fprintf(stderr,"[LEG %d] PWM: %f\n", leg.ID, leg.pwm);
  return EXIT_SUCCESS;
}

/* HOOKS */

int service_startup(uint64_t watchdog_interval) {
  timeout_ms = (int)(watchdog_interval / 1000);
  IMU = imu_open(timeout_ms);

  if (!IMU) {
    fprintf(stderr, "[startup] Failed to acquire IMU!\n");
    return -errno;
  }

  int r;
  struct imu_sample sample;

  r = get_median_sample(&sample);

  if (r < 0) {
    fprintf(stderr, "[startup] Failed to get IMU samples: %s\n", strerror(errno));
    return -errno;
  }
  if (!r) {
    fprintf(stderr, "[startup] No IMU samples returned!\n");
    return -ENODATA;
  }

  init_PID(&XAxisPID, (float)atan2(sample.x, sample.z));
  init_PID(&YAxisPID, (float)atan2(sample.y, sample.z));

  prev_ts = sample.timestamp_ns;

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
  int r;
  struct imu_sample sample;

  /* acquire sample */

  r = get_median_sample(&sample);

  if (r < 0) {
    fprintf(stderr, "[loop] Failed to get IMU samples: %s\n", strerror(errno));
    return -errno;
  }
  if (!r) {
    fprintf(stderr, "[loop] No IMU samples available. Skipping iteration. \n");
    return EXIT_SUCCESS;
  }

  /* get the change in time */

  float dt = (float)(sample.timestamp_ns - prev_ts) / 1e9f;

  XAxisPID.T = dt;
  YAxisPID.T = dt;

  /* actual pid update */

  float pwmx = PIDController_Update(&XAxisPID, 0, (float)atan2(sample.x, sample.z));
  float pwmy = PIDController_Update(&YAxisPID, 0, (float)atan2(sample.y, sample.z));

  /* now we need to split the 2 plane pwm among the legs themselves and then set pwm for each*/

  for (int i = 0; i < LEG_COUNT; i++) {
    float newpwm = 0;
    leg_t leg = Legs[i];

    newpwm += pwmx * (float)cos(leg.offset);
    newpwm -= pwmy * (float)sin(leg.offset);

    newpwm *= (float)leg.direction;

    if (newpwm > 100) {
      newpwm = 100;
    } else if (newpwm < -100) {
      newpwm = -100;
    }

    leg.pwm = newpwm;

    if (set_leg_pwm(leg)) {
      return -errno;
    }
  }

  // /* for now just print */
  //
  // fprintf(stderr, "[loop] x plane pwm: %f, y plane pwm: %f\n", pwmx, pwmy);

  /* update previous time */
  prev_ts = sample.timestamp_ns;

  return EXIT_SUCCESS;
}


