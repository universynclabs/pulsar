# Pulsar on a Raspberry Pi

Supported: any model with Raspberry Pi OS and `/dev/hwrng`. Reference board: Raspberry Pi 4.

## 1. Flash

Write **Raspberry Pi OS Lite (64-bit)** to the memory card with [Raspberry Pi Imager](https://www.raspberrypi.com/software/). In the Imager settings, set the hostname, the user and the Wi-Fi, and enable SSH.

## 2. Connect

```bash
ssh yourname@pulsar.local
ls -l /dev/hwrng
```

## 3. Build

```bash
sudo apt update
sudo apt install -y git build-essential pkg-config libsodium-dev libcurl4-openssl-dev
git clone https://github.com/universynclabs/pulsar.git
cd pulsar
make test SANITIZERS=
make PROFILE=universync   # or: make
```

## 4. Install

```bash
sudo boards/raspberry-pi/install.sh build/pulsar-universync
```

The script installs a service that starts at every boot and runs as the `pulsar` user. It enables network time and prints the public key.

No pulse is sent while the clock is not synchronized with the network.

## 5. Settings

The generic profile requires one `url`. The universync profile requires no setting.

```bash
sudo nano /var/lib/pulsar/pulsar.conf
sudo systemctl restart pulsar
```

```
url = https://example.com/pulse
number_bits = 1024
interval_seconds = 1
```

## Commands

| Action         | Command                       |
| -------------- | ----------------------------- |
| Follow the log | `journalctl -u pulsar -f`     |
| Service status | `systemctl status pulsar`     |
| Clock status   | `timedatectl`                 |
| Public key     | `sudo -u pulsar pulsar key`   |
| Stop           | `sudo systemctl stop pulsar`  |
| Start          | `sudo systemctl start pulsar` |

## Update

```bash
git pull
make PROFILE=universync
sudo boards/raspberry-pi/install.sh build/pulsar-universync
```

The device key and the settings are preserved.

## Remove

```bash
sudo systemctl disable --now pulsar
sudo rm /etc/systemd/system/pulsar.service /usr/local/bin/pulsar /etc/udev/rules.d/60-pulsar-hwrng.rules
```

The device key is not removed. It remains in `/var/lib/pulsar`.
