################################################################################
#
# netbox
#
################################################################################

NETBOX_VERSION = 1.0
NETBOX_SITE = $(BR2_EXTERNAL_NETBOX_PATH)/package/src
NETBOX_SOURCE = program.c
NETBOX_SITE_METHOD = local
NETBOX_LICENSE = MIT
NETBOX_LICENSE_FILES =

define NETBOX_BUILD_CMDS
    $(TARGET_CC) $(TARGET_CFLAGS) -o $(@D)/netbox $(@D)/program.c
endef

define NETBOX_INSTALL_TARGET_CMDS
    $(INSTALL) -m 0755 $(@D)/netbox $(TARGET_DIR)/usr/bin/netbox
endef

$(generic-package)