# Pulsar on a Raspberry Pi

Works on any model with Raspberry Pi OS and `/dev/hwrng`. Reference board: Raspberry Pi 4.

## 1. Flash

With [Raspberry Pi Imager](https://www.raspberrypi.com/software/), write **Raspberry Pi OS Lite (64-bit)** to the memory card. In the settings, set a hostname, a user, your Wi-Fi, and turn on SSH.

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

The Pulsar now starts at every boot, as its own `pulsar` user. The script prints its public key. Give this key to the receiving server.

A Pulsar sends nothing until the network has set the clock. The script turns network time on.

## 5. Settings

The generic profile needs a web address. The universync profile needs nothing.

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

| To                | Run                           |
| ----------------- | ----------------------------- |
| Follow the Pulsar | `journalctl -u pulsar -f`     |
| Check it runs     | `systemctl status pulsar`     |
| Check the clock   | `timedatectl`                 |
| Show the key      | `sudo -u pulsar pulsar key`   |
| Stop              | `sudo systemctl stop pulsar`  |
| Start             | `sudo systemctl start pulsar` |

## Update

```bash
git pull
make PROFILE=universync
sudo boards/raspberry-pi/install.sh build/pulsar-universync
```

The device key and the settings are kept.

## Remove

```bash
sudo systemctl disable --now pulsar
sudo rm /etc/systemd/system/pulsar.service /usr/local/bin/pulsar /etc/udev/rules.d/60-pulsar-hwrng.rules
```

The device key stays in `/var/lib/pulsar`.
