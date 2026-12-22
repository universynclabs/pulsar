#!/bin/sh
# Installs a built Pulsar on a Raspberry Pi and starts it at every boot.
#
#   sudo boards/raspberry-pi/install.sh build/pulsar-universync
set -eu

program="${1:-}"
here="$(cd "$(dirname "$0")" && pwd)"

if [ "$(id -u)" -ne 0 ]; then
    echo "Run this script with sudo." >&2
    exit 1
fi
if [ ! -x "$program" ]; then
    echo "Usage: sudo $0 build/pulsar-<profile>" >&2
    exit 1
fi
if [ ! -c /dev/hwrng ]; then
    echo "This computer has no hardware random generator at /dev/hwrng." >&2
    exit 1
fi

# Dedicated system user: no login, no home.
if ! id pulsar >/dev/null 2>&1; then
    useradd --system --no-create-home --shell /usr/sbin/nologin pulsar
fi

# /dev/hwrng is readable by root only by default. Grants read access to the pulsar group.
cat > /etc/udev/rules.d/60-pulsar-hwrng.rules <<'RULE'
SUBSYSTEM=="misc", KERNEL=="hw_random", GROUP="pulsar", MODE="0440"
RULE
udevadm control --reload
udevadm trigger --name-match=hwrng

# No pulse is sent while the clock is not synchronized with the network.
timedatectl set-ntp true

install -m 0755 "$program" /usr/local/bin/pulsar
install -m 0644 "$here/pulsar.service" /etc/systemd/system/pulsar.service
install -d -m 0700 -o pulsar -g pulsar /var/lib/pulsar

systemctl daemon-reload
systemctl enable --now pulsar.service

sleep 2
echo
echo "The Pulsar is running. Its public key:"
runuser -u pulsar -- /usr/local/bin/pulsar key --dir /var/lib/pulsar
echo
echo "Clock set by the network: $(timedatectl show --property=NTPSynchronized --value)"
echo "Follow it with: journalctl -u pulsar -f"
