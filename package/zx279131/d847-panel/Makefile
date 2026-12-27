include $(TOPDIR)/rules.mk

PKG_NAME:=d847-panel
PKG_RELEASE:=1
PKG_LICENSE:=GPL-2.0-only

include $(INCLUDE_DIR)/kernel.mk
include $(INCLUDE_DIR)/package.mk

define KernelPackage/d847-keys
  SUBMENU:=Other modules
  TITLE:=SK-D847 panel inputs
  DEPENDS:=@TARGET_zx279131
  FILES:=$(PKG_BUILD_DIR)/d847_keys.ko
endef

define Package/d847-panel
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=SK-D847 front panel
  DEPENDS:=@TARGET_zx279131 +hostapd-utils +kmod-d847-keys
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	$(CP) ./src/* $(PKG_BUILD_DIR)/
endef

define Build/Compile
	$(KERNEL_MAKE) M=$(PKG_BUILD_DIR) modules
	$(TARGET_CC) $(TARGET_CFLAGS) $(TARGET_CPPFLAGS) -o $(PKG_BUILD_DIR)/d847-panel $(PKG_BUILD_DIR)/panel.c $(TARGET_LDFLAGS)
endef

define Package/d847-panel/install
	$(INSTALL_DIR) $(1)/usr/sbin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/d847-panel $(1)/usr/sbin/
	$(CP) ./files/. $(1)/
endef

$(eval $(call KernelPackage,d847-keys))
$(eval $(call BuildPackage,d847-panel))
