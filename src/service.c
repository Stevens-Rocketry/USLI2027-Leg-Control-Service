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
#include <pwm.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <systemd/sd-login.h>

#include "PID.h"
#include "leg.h"

#define KP 100
#define KI 10
#define KD 0

#define TAU 0.02f

#define INTG_MIN (-50)
#define INTG_MAX 50

#define SAMPLE_COUNT 8
#define PWM_PERIOD_NS 983040
#define PWM_ALL_CHANNELS 16

#define DEF_S_NAME "legcontrol"

static int timeout_ms;
static int64_t prev_ts;

static PIDController XAxisPID;
static PIDController YAxisPID;

static struct imu* IMU;
static struct pwm_chip* PWM;
static struct pwm* allPWM;

static const struct pwm_waveform offPWM = {
  .period_length_ns = PWM_PERIOD_NS
};

_Static_assert(INTG_MIN < 100 && INTG_MIN > -100, "Integrator minimum out of bounds!");
_Static_assert(INTG_MAX < 100 && INTG_MAX > -100, "Integrator maximum out of bounds!");
_Static_assert(INTG_MIN < INTG_MAX, "Integrator minimum exceeds integrator maximum!");

/* HELPERS */

static int pwm_all_off(void) {
  return pwm_set_waveform(allPWM, &offPWM);
}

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

static int setValue(float *targetval, const char* newval) {
  char* end;
  errno = 0;
  float fval = strtof(newval, &end);

  if (end == newval) {
    return -EINVAL;
  }
  if (*end != '\0' && *end != '\n') {
    return -EINVAL;
  }
  if (errno == ERANGE) {
    return -ERANGE;
  }
  if (!isfinite(fval)) {
    return -EINVAL;
  }

  *targetval = fval;

  return EXIT_SUCCESS;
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
  int r;

  struct pwm_waveform newform = {
    .period_length_ns = PWM_PERIOD_NS,
    .duty_length_ns = (uint64_t)(PWM_PERIOD_NS * fabs(leg.pwm) / 100)
  };

  struct pwm* actionPWM = leg.pwm > 0 ? leg.forwardPWM : leg.backPWM;
  struct pwm* brakePWM = leg.pwm > 0 ? leg.backPWM : leg.forwardPWM;

  r = pwm_set_waveform(brakePWM, &offPWM);
  if (r == -1) {
    r = errno;
    fprintf(stderr, "[loop][LEG %d] Failed to set brake PWM: %s\n", leg.ID, strerror(r));
    return -r;
  }

  r = pwm_set_waveform(actionPWM, &newform);
  if (r == -1) {
    r = errno;
    fprintf(stderr, "[loop][LEG %d] Failed to set action PWM: %s\n", leg.ID, strerror(r));
    return -r;
  }

  return EXIT_SUCCESS;
}

/* HOOKS */

int service_startup(uint64_t watchdog_interval) {
  int r;

  PWM = pwm_chip_open_by_number(0);

  if (!PWM) {
    r = errno;
    fprintf(stderr, "[startup] Failed to open PWM chip!: %s\n", strerror(r));
    return -r;
  }

  allPWM = pwm_chip_get_pwm(PWM, PWM_ALL_CHANNELS);

  if (!allPWM) {
    r = errno;
    fprintf(stderr, "[startup] Failed to acquire pwm channel for all pwm channels!: %s\n", strerror(r));
    return -r;
  }

  if (pwm_all_off() < 0) {
    r = errno;
    fprintf(stderr, "[startup] Failed to zero PWM channels!: %s\n", strerror(r));
    return -r;
  }

  for (int i = 0; i < LEG_COUNT; i++) {
    leg_t* leg = &Legs[i];

    leg->forwardPWM = pwm_chip_get_pwm(PWM, leg->forwardChannel);

    if (!leg->forwardPWM) {
      r = errno;
      fprintf(stderr, "[startup] Failed to get pwm channel %d for leg %d!: %s\n", leg->forwardChannel, leg->ID, strerror(r));
      return -r;
    }

    leg->backPWM = pwm_chip_get_pwm(PWM, leg->backChannel);

    if (!leg->backPWM) {
      r = errno;
      fprintf(stderr, "[startup] Failed to get pwm channel %d for leg %d!: %s\n", leg->backChannel, leg->ID, strerror(r));
      return -r;
    }
  }

  timeout_ms = (int)(watchdog_interval / 1000);
  IMU = imu_open(timeout_ms);

  if (!IMU) {
    r = errno;
    fprintf(stderr, "[startup] Failed to acquire IMU!\n");
    return -r;
  }

  struct imu_sample sample;

  r = get_median_sample(&sample);

  if (r < 0) {
    r = errno;
    fprintf(stderr, "[startup] Failed to get IMU samples: %s\n", strerror(r));
    return -r;
  }
  if (!r) {
    fprintf(stderr, "[startup] No IMU samples returned!\n");
    return -ENODATA;
  }

  init_PID(&XAxisPID, (float)atan2(sample.x, sample.z));
  init_PID(&YAxisPID, (float)atan2(sample.y, sample.z));

  r = service_reload();
  if (r < 0 && r != -ENOENT) {
    fprintf(stderr, "[startup] Failed to load configuration! Using defaults.\n");
  }

  prev_ts = sample.timestamp_ns;

  return EXIT_SUCCESS;
}

int service_shutdown() {
  int r = EXIT_SUCCESS;
  if (pwm_all_off() < 0) {
    r = -errno;
    fprintf(stderr, "[shutdown] Failed to stop motors: %s\n", strerror(-r));
  }

  pwm_chip_close(PWM);

  imu_close(IMU);
  return r;
}

int service_reload() {
  char *sname;
  char fpath[PATH_MAX], conbuf[BUFSIZ];
  /* DO NOT CHANGE ORDER, ONLY APPEND. INDEX POSITION TIED TO BEHAVIOR */
  char *keywords[] = {"KP", "KI", "KD", "TAU", "INTG_MIN", "INTG_MAX"};
  int r, usedef = 0;
  FILE *fp;

  r = sd_pid_get_unit(0, &sname);
  if (r < 0) {
    fprintf(stderr, "[reload] Failed to identify service name, using default %s: %s\n", DEF_S_NAME, strerror(-r));
    usedef = 1;
  } else {
    char *dot = strchr(sname, '.');

    if (dot != NULL) {
      *dot = '\0';
    }
  }

  r = snprintf(fpath, PATH_MAX, "/etc/%s.conf", usedef ? DEF_S_NAME : sname);

  if (!usedef) {
    free(sname);
  }

  if (r < 0 || (size_t)r >= PATH_MAX) {
    if (r < 0 ) {
      r = errno;
      fprintf(stderr, "[reload] Failed to generate config file path: %s\n", strerror(errno));
      return -r;
    }
    fprintf(stderr, "[reload] Generated config file path too long!\n");
    return -ENAMETOOLONG;
  }

  fp = fopen(fpath, "r");

  if (!fp) {
    r = errno;
    if (r != ENOENT) {
      fprintf(stderr, "[reload] Failed to open config file %s: %s\n", fpath, strerror(errno));
    }
    return -r;
  }

  float newIntMin = XAxisPID.limMinInt, newIntMax = XAxisPID.limMaxInt;

  while (fgets(conbuf, BUFSIZ, fp) != NULL) {
    int recogline = 0;
    for (size_t i = 0; i < sizeof(keywords)/sizeof(keywords[0]); i++) {
      if (strncmp(keywords[i], conbuf, strlen(keywords[i])) == 0) {
        recogline = 1;
        char *value = conbuf + strlen(keywords[i]) + 1;
        float dummy = 0;

        if (*(value-1) != '=') goto invalid_config;

        switch (i) {
        case 0:
            if (setValue(&XAxisPID.Kp, value)) goto invalid_config;
            if (setValue(&YAxisPID.Kp, value)) goto invalid_config;
            break;
        case 1:
            if (setValue(&XAxisPID.Ki, value)) goto invalid_config;
            if (setValue(&YAxisPID.Ki, value)) goto invalid_config;
            break;
        case 2:
            if (setValue(&XAxisPID.Kd, value)) goto invalid_config;
            if (setValue(&YAxisPID.Kd, value)) goto invalid_config;
            break;
        case 3:
            if (setValue(&dummy, value)) goto invalid_config;
            if (dummy <= 0) goto invalid_config;

            XAxisPID.tau = dummy;
            YAxisPID.tau = dummy;
            break;
        case 4:
            if (setValue(&dummy, value)) goto invalid_config;
            if (dummy <= -100 || dummy >= 100) goto invalid_config;

            newIntMin = dummy;
            break;
        case 5:
            if (setValue(&dummy, value)) goto invalid_config;
            if (dummy <= -100 || dummy >= 100) goto invalid_config;

            newIntMax = dummy;
            break;
        default:
          goto invalid_config;
        }
        continue;
invalid_config:
        fprintf(stderr, "[reload] Invalid value in config file '%s'. Skipping.\n", conbuf);
      }
    }
    if (!recogline) {
      fprintf(stderr, "[reload] Unrecognized line in config file '%s'. Skipping.\n", conbuf);
    }
  }

  if (ferror(fp)) {
    r = errno;
    fprintf(stderr, "[reload] Failed to read config file: %s\n", strerror(errno));
    fclose(fp);
    return -r;
  }

  if (!(newIntMin < newIntMax)) {
    fprintf(stderr, "[reload] Invalid config requests integrator minimum to be higher than integrator maximum!\n");
  } else {
    XAxisPID.limMinInt = newIntMin;
    YAxisPID.limMinInt = newIntMin;
    XAxisPID.limMaxInt = newIntMax;
    YAxisPID.limMaxInt = newIntMax;
  }

  fclose(fp);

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
    r = errno;
    if (r == EINTR) {
      return EXIT_SUCCESS;
    }
    fprintf(stderr, "[loop] Failed to get IMU samples: %s\n", strerror(r));
    return -r;
  }
  if (!r) {
    fprintf(stderr, "[loop] No IMU samples available. Skipping iteration and stopping motors.\n");
    return pwm_all_off() < 0 ? -errno : EXIT_SUCCESS;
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
    leg_t* leg = &Legs[i];

    newpwm += pwmx * (float)cos(leg->offset);
    newpwm -= pwmy * (float)sin(leg->offset);

    newpwm *= (float)leg->direction;

    if (newpwm > 100) {
      newpwm = 100;
    } else if (newpwm < -100) {
      newpwm = -100;
    }

    leg->pwm = newpwm;

    if ((r = set_leg_pwm(*leg))) {
      return r;
    }
  }

  /* update previous time */
  prev_ts = sample.timestamp_ns;

  return EXIT_SUCCESS;
}


