# SPDX-License-Identifier: GPL-2.0-only

define Device/skyworth_sk-d847
  $(Device/zx279131-onu)
  DEVICE_VENDOR := Skyworth
  DEVICE_MODEL := SK-D847
  DEVICE_DTS := zx279131-skyworth-sk-d847
  SUPPORTED_DEVICES += skyworth,sk-d847
  DEVICE_PACKAGES += kmod-mt7915e kmod-mt7916-firmware wpad-openssl zte-wlan-caldata \
                     kmod-usb-storage kmod-usb-storage-uas kmod-fs-vfat kmod-fs-exfat \
                     kmod-fs-ext4 kmod-nls-cp437 kmod-nls-iso8859-1 kmod-nls-utf8 \
                     block-mount usbutils pciutils ethtool iw-full tc-full \
                     kmod-sched-flower kmod-sched-core kmod-zx279131-omci1 zmesh-agent d847-panel
  IMAGES :=
endef
TARGET_DEVICES += skyworth_sk-d847
