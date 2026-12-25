# USLI2027-Leg-Control-Service

Leg control systemd service (`lcservice`) that levels the payload by driving its three leg motors based on tilt readings from the IMU.

## Requirements

- libsystemd (Arch: `systemd-libs`, Debian/Ubuntu: `libsystemd-dev`), and systemd 253 or newer at runtime
- [libimu](https://github.com/Stevens-Rocketry/LSM6DS3TR-C-rp4-library) and [libpwm](https://git.kernel.org/pub/scm/linux/kernel/git/ukleinek/libpwm.git)
- gcc with C23 support, make
- LSM6DS3TR-C and PCA9685 (address `0x40`) on I2C, with their device tree overlays loaded
- Root access

## Build

```sh
make
```

## Install and run

```sh
sudo install -m 0755 lcservice /usr/bin/lcservice
sudo install -m 0644 legcontrol.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now legcontrol
```

On the payload image, the `lcservice` recipe in [RocketryUSLIPayloadYocto20262027](https://github.com/Stevens-Rocketry/RocketryUSLIPayloadYocto20262027) installs it, disabled by default.

## Test

```sh
systemctl is-active legcontrol   # should print "active"
systemctl reload legcontrol      # should return to active
journalctl -u legcontrol -f      # view logs
```

CI runs the service with `test/fake_hardware.c` in place of the IMU and PCA9685.

## How it works

On each loop, `lcservice` takes the median of the newest accelerometer samples and calculates the x and y tilt. One PID controller per axis turns the tilt into a motor output, which is split between the legs and limited to ±100%. If the IMU returns no samples, the motors are stopped.

If the service fails, systemd restarts it after 5 s. After 10 starts within 120 s it stays stopped until a reboot or `systemctl reset-failed legcontrol` and a manual start.

## Legs

The IMU's +x axis points at the forward leg.

| Leg | Forward channel | Back channel |
|---|---|---|
| 0, forward | 0 | 1 |
| 1, back right | 2 | 3 |
| 2, back left | 4 | 5 |

If a motor runs backwards, change its `.direction` in `src/leg.h`.

## Layout

| What | Where |
|---|---|
| Daemon lifecycle (signals, watchdog, sd_notify) | `src/lcservice.c` |
| Leveling logic and PID gains | `src/service.c` |
| Leg channels, angles and directions | `src/leg.h` |
| PID controller, from [pms67/PID](https://github.com/pms67/PID) | `src/PID.c` |
| Timing constants | `src/lcservice.h` |
| Fake IMU and PWM libraries for CI | `test/fake_hardware.c` |
