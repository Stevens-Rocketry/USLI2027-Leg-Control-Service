/*
 *    Fake libimu and libpwm, so CI can run the service without hardware.
 */

#include <errno.h>
#include <imu.h>
#include <pwm.h>
#include <time.h>

/* the service only checks that handles are not NULL */
static int handle;

struct imu *imu_open(int) {
  return (struct imu *)&handle;
}

void imu_close(struct imu *) {
}

/* tilted 90 degrees on both axes, so the leg PWM goes past 100 unless it is clamped */
int imu_read_fresh(struct imu *, struct imu_sample *out, int, int, enum imu_sensor sensor) {
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  *out = (struct imu_sample){
    .sensor = sensor,
    .x = 9.81,
    .y = 9.81,
    .timestamp_ns = ts.tv_sec * 1000000000LL + ts.tv_nsec
  };
  return 1;
}

int imu_median(const struct imu_sample *in, int, struct imu_sample *out) {
  *out = *in;
  return 0;
}

struct pwm_chip *pwm_chip_open_by_number(unsigned int) {
  return (struct pwm_chip *)&handle;
}

void pwm_chip_close(struct pwm_chip *) {
}

struct pwm *pwm_chip_get_pwm(struct pwm_chip *, unsigned int) {
  return (struct pwm *)&handle;
}

/* the real library also rejects a duty longer than the period */
int pwm_set_waveform(struct pwm *, const struct pwm_waveform *wf) {
  if (wf->duty_length_ns > wf->period_length_ns) {
    errno = EINVAL;
    return -1;
  }
  return 0;
}
