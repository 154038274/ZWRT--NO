// SPDX-License-Identifier: GPL-2.0-only
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int sample(void)
{
	int bits;
	FILE *f = fopen("/proc/d847_keys", "r");
	if (!f) return -1;
	int ok = fscanf(f, "%d", &bits);
	fclose(f);
	return ok == 1 && bits >= 0 && bits < 16 ? bits : -1;
}

static int starts(const char *path, const char *prefix)
{
	char buf[64];
	FILE *f = fopen(path, "r");
	if (!f) return 0;
	int ok = fgets(buf, sizeof(buf), f) && !strncmp(buf, prefix, strlen(prefix));
	fclose(f);
	return ok;
}

static void led(const char *name, int on)
{
	char path[128];
	snprintf(path, sizeof(path), "/sys/class/leds/%s/brightness", name);
	if (starts(path, on ? "1" : "0")) return;
	FILE *f = fopen(path, "w");
	if (f) {
		fputs(on ? "1" : "0", f);
		fclose(f);
	}
}

static int carrier(const char *name)
{
	char path[96];
	snprintf(path, sizeof(path), "/sys/class/net/%s/carrier", name);
	return starts(path, "1");
}

static time_t wps_until;
static void update(const char *uplink, time_t now)
{
	int dark = !access("/tmp/leds_dark", F_OK);
	int pon = starts("/sys/class/net/pon0/xpon/onu_state", "O5");
	int active = !strcmp(uplink, "bridge") ?
		(pon || carrier("lan1") || carrier("lan2") || carrier("lan3") || carrier("lan4")) :
		carrier(uplink);
	led("green:power", !dark);
	led("green:wan", !dark && active);
	led("green:pon", !dark && pon);
	led("red:fault", !dark && !strcmp(uplink, "pon0") && !pon &&
	    starts("/sys/class/net/pon0/xpon/rx_los", "1"));
	led("green:wlan", !dark && (carrier("phy0-ap0") || carrier("phy1-ap0")));
	led("green:wps", !dark && now < wps_until && (now & 1));
	led("green:usb-1", !dark && !access("/sys/bus/usb/devices/1-1", F_OK));
	led("green:usb-2", !dark && (!access("/sys/bus/usb/devices/2-1", F_OK) ||
	    !access("/sys/bus/usb/devices/3-1", F_OK)));
}

static void release(int key, long ms, time_t now)
{
	int rc = 0;
	if (ms < 100) return;
	switch (key) {
	case 0:
		if (ms < 8000 || ms > 30000) return;
		rc = system("ACTION=released SEEN=8 /etc/rc.button/reset");
		break;
	case 1:
		rc = system("ACTION=released /etc/rc.button/lights_toggle");
		if (!rc)
			rc = system("echo none > /sys/class/leds/green:wan/trigger");
		break;
	case 2:
		rc = system("ACTION=released /etc/rc.button/rfkill");
		break;
	case 3:
		rc = system("SEEN=0 /etc/rc.wps/40-wps_ap");
		if (!rc) wps_until = now + 120;
		break;
	}
	fprintf(stderr, "key=%d duration=%ldms result=%d\n", key, ms, rc);
}

int main(int argc, char **argv)
{
	if (!starts("/tmp/sysinfo/board_name", "skyworth,sk-d847\n")) return 1;
	if (argc == 2 && !strcmp(argv[1], "--check")) {
		printf("keys=%d\n", sample());
		return sample() < 0;
	}
	int last = -1, stable = -1, count = 0;
	long down[4] = {0};
	time_t tick = 0;
	for (;;) {
		struct timespec ts;
		int bits = sample();
		if (bits < 0) return 1;
		clock_gettime(CLOCK_MONOTONIC, &ts);
		long ms = ts.tv_sec * 1000L + ts.tv_nsec / 1000000;
		if (bits != last) { last = bits; count = 0; }
		if (count < 3 && ++count == 3) {
			for (int k = 0; stable >= 0 && k < 4; k++) {
				if (!((stable ^ bits) & (1 << k))) continue;
				if (bits & (1 << k)) down[k] = ms;
				else if (down[k]) {
					release(k, ms - down[k], ts.tv_sec);
					down[k] = 0;
				}
			}
			stable = bits;
		}
		if (tick != ts.tv_sec) {
			tick = ts.tv_sec;
			if (tick < wps_until && !(tick % 3) &&
			    system("for ap in phy0-ap0 phy1-ap0; do ubus call hostapd.$ap wps_status 2>/dev/null; done | grep -q 'pbc_status.*Active'"))
				wps_until = 0;
			update(argc > 1 ? argv[1] : "pon0", tick);
		}
		usleep(30000);
	}
}
