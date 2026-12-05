/* USB device setup, after zephyr/samples/subsys/usb/common/sample_usbd_init.c */
#include "usb.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/usb/usbd.h>
#include <zephyr/usb/class/usbd_msc.h>

LOG_MODULE_REGISTER(usb, LOG_LEVEL_INF);

/* Zephyr's test VID; fine for a one-off device on your own desk */
USBD_DEVICE_DEFINE(sid_usbd, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)), 0x2fe3, 0x0100);

USBD_DESC_LANG_DEFINE(sid_lang);
USBD_DESC_MANUFACTURER_DEFINE(sid_mfr, "Scope Clock");
USBD_DESC_PRODUCT_DEFINE(sid_product, "SID player");
USBD_DESC_SERIAL_NUMBER_DEFINE(sid_sn);
USBD_DESC_CONFIG_DEFINE(fs_cfg_desc, "FS Configuration");
USBD_CONFIGURATION_DEFINE(sid_fs_config, 0, 50 /* x 2 mA */, &fs_cfg_desc);

USBD_DEFINE_MSC_LUN(ram, "RAM", "Scope", "SID player", "1.00");

static const char *const blocklist[] = {"dfu_dfu", NULL};

int usb_start(void)
{
	int err;

	err = usbd_add_descriptor(&sid_usbd, &sid_lang);
	err = err ?: usbd_add_descriptor(&sid_usbd, &sid_mfr);
	err = err ?: usbd_add_descriptor(&sid_usbd, &sid_product);
	err = err ?: usbd_add_descriptor(&sid_usbd, &sid_sn);
	err = err ?: usbd_add_configuration(&sid_usbd, USBD_SPEED_FS, &sid_fs_config);
	err = err ?: usbd_register_all_classes(&sid_usbd, USBD_SPEED_FS, 1, blocklist);
	if (err) {
		LOG_ERR("USB setup failed: %d", err);
		return err;
	}
	if (IS_ENABLED(CONFIG_USBD_CDC_ACM_CLASS)) {
		/* Composite with an interface association */
		usbd_device_set_code_triple(&sid_usbd, USBD_SPEED_FS, USB_BCC_MISCELLANEOUS, 0x02,
					    0x01);
	} else {
		usbd_device_set_code_triple(&sid_usbd, USBD_SPEED_FS, 0, 0, 0);
	}

	err = usbd_init(&sid_usbd);
	err = err ?: usbd_enable(&sid_usbd);
	if (err) {
		LOG_ERR("USB enable failed: %d", err);
	}
	return err;
}
